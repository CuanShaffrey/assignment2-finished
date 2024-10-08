//--------------------------------------------------------------------------------------------------
// System Programming                         I/O Lab                                     Fall 2023
//
/// @file
/// @brief resursively traverse directory tree and list all entries
/// @author <yourname>
/// @studid <studentid>
//--------------------------------------------------------------------------------------------------

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <errno.h>
#include <unistd.h>
#include <stdarg.h>
#include <assert.h>
#include <grp.h>
#include <pwd.h>

#define MAX_DIR 64            ///< maximum number of supported directories

/// @brief output control flags
#define F_TREE      0x1       ///< enable tree view
#define F_SUMMARY   0x2       ///< enable summary
#define F_VERBOSE   0x4       ///< turn on verbose mode

/// @brief struct holding the summary
struct summary {
  unsigned int dirs;          ///< number of directories encountered
  unsigned int files;         ///< number of files
  unsigned int links;         ///< number of links
  unsigned int fifos;         ///< number of pipes
  unsigned int socks;         ///< number of sockets

  unsigned long long size;    ///< total size (in bytes)
  unsigned long long blocks;  ///< total number of blocks (512 byte blocks)
};


/// @brief abort the program with EXIT_FAILURE and an optional error message
///
/// @param msg optional error message or NULL
void panic(const char *msg)
{
  if (msg) fprintf(stderr, "%s\n", msg);
  exit(EXIT_FAILURE);
}


/// @brief read next directory entry from open directory 'dir'. Ignores '.' and '..' entries
///
/// @param dir open DIR* stream
/// @retval entry on success
/// @retval NULL on error or if there are no more entries
struct dirent *getNext(DIR *dir)
{
  struct dirent *next;
  int ignore;

  do {
    errno = 0;
    next = readdir(dir);
    if (errno != 0) perror(NULL);
    ignore = next && ((strcmp(next->d_name, ".") == 0) || (strcmp(next->d_name, "..") == 0));
  } while (next && ignore);

  return next;
}


/// @brief qsort comparator to sort directory entries. Sorted by name, directories first.
///
/// @param a pointer to first entry
/// @param b pointer to second entry
/// @retval -1 if a<b
/// @retval 0  if a==b
/// @retval 1  if a>b
static int dirent_compare(const void *a, const void *b)
{
    struct dirent *e1 = *(struct dirent **)a;
    struct dirent *e2 = *(struct dirent **)b;

    // Directories should come before files
    if (e1->d_type != e2->d_type) {
        if (e1->d_type == DT_DIR) return -1;
        if (e2->d_type == DT_DIR) return 1;
    }

    // If both are directories or both are files, sort alphabetically by name
    return strcmp(e1->d_name, e2->d_name);
}


/// @brief recursively process directory @a dn and print its tree
///
/// @param dn absolute or relative path string
/// @param pstr prefix string printed in front of each entry
/// @param stats pointer to statistics
/// @param flags output control flags (F_*)
void processDir(const char *dn, const char *pstr, struct summary *stats, unsigned int flags)
{
   DIR *dir;
    struct dirent *current; //creating a current file/directory
    struct stat statbuf;
    int elementCount = 0; // a counter for the elements in the arraylist
    struct dirent **elementList = NULL; //an arraylist of ellemnets
    int combined_len; //a length to get the deatiled summery in the right place
    int remaining_width; // the reult of that


    //error handling if you dont have permission
    if ((dir = opendir(dn)) == NULL) {
        if(flags & F_TREE) {
          printf("`-ERROR: Permission denied\n"); // adding `- for a fancy tree
        }
        else{
          printf(" ERROR: Permission denied\n");
        }
        return;
    }

    // putting the elements in the arraylist
    while((current = getNext(dir)) != NULL){
      elementList = realloc(elementList, sizeof(struct dirent *) *(elementCount +1));
      elementList[elementCount] = malloc(sizeof(struct dirent));
      memcpy(elementList[elementCount], current, sizeof(struct dirent));
      elementCount++;

    }

    //sorting the array list
    qsort(elementList, elementCount, sizeof(struct dirent * ), dirent_compare);


      // for loop goimg through each entry
    for (int i = 0; i < elementCount; i++) {
        size_t fullPathLen = strlen(dn) + strlen(elementList[i]->d_name) + 2;  // creating the space for the full path
        char *fullPath = malloc(fullPathLen);
        snprintf(fullPath, fullPathLen, "%s/%s", dn, elementList[i]->d_name); 

        // if the stat is empty
        if (lstat(fullPath, &statbuf) == -1) {
            perror("lstat");
            free(fullPath);
            continue;
        }

        // adding up the diffrent file typr
        if (S_ISREG(statbuf.st_mode)) {
            stats->files++;  // for file
        } 
        else if (S_ISDIR(statbuf.st_mode)) {
            stats->dirs++;   // for directories
        } 
        else if (S_ISLNK(statbuf.st_mode)) {
            stats->links++;  // for links
        } 
        else if (S_ISFIFO(statbuf.st_mode)) {
            stats->fifos++;  // for pipes
        } 
        else if (S_ISSOCK(statbuf.st_mode)) {
            stats->socks++;  // for socket
        }

         // getting the total size and blocks
        stats->size += statbuf.st_size;
        stats->blocks += statbuf.st_blocks;

          // getting the group and password for when the detailed summory is called
           struct passwd *pw = getpwuid(statbuf.st_uid);
           struct group *gr = getgrgid(statbuf.st_gid);

           // in case detailed summory is called, each entry name is gien a limmit however it is not used
           // unless -v flag is set off
           char filename[51];
           if (strlen(elementList[i]->d_name) > 50) {
               strncpy(filename, elementList[i]->d_name, 47);
               filename[47] = '.';
               filename[48] = '.';
               filename[49] = '.';
               filename[50] = '\0';
           } else {
               strncpy(filename, elementList[i]->d_name, 50);
               filename[50] = '\0';
           }

           // For when v- flag is set  
           char type = ' ';
           if (S_ISDIR(statbuf.st_mode)) { // directory is set as d
               type = 'd';
           } else if (S_ISLNK(statbuf.st_mode)) { // link is set to l 
               type = 'l';
           } else if (S_ISFIFO(statbuf.st_mode)) { // fifo is set to f
               type = 'f';
           } else if (S_ISSOCK(statbuf.st_mode)) { // socket is set to s
               type = 's';
           }

        // this is if the fancy tree (-t) is set
        if (flags & F_TREE) {
            char newPrefix[512];  

            // for the first level indention
            if (strcmp(pstr, "") == 0) {
                if (i == elementCount - 1) {
                    // for the last element of the first level `- is printed before
                    if(!(flags & F_VERBOSE)){ // for non detailed summory
                    printf("`-%s\n", elementList[i]->d_name);
                    snprintf(newPrefix, sizeof(newPrefix), "  ");  // make new prefix
                    }
                    else{ // for detailed summory
                      combined_len = strlen(filename) + strlen("`-"); 
                      remaining_width = 54 - combined_len;
                      printf("`-%s%*s  %-10s:%-10s  %10ld  %8ld  %c\n",
                       filename,                   //file name
                       remaining_width, "",        // space
                       pw->pw_name,                // user
                       gr->gr_name,                // group
                       (long)statbuf.st_size,      // size
                       (long)statbuf.st_blocks,    // blocks
                      type);

                      snprintf(newPrefix, sizeof(newPrefix), "  ");
                    }


                } else {
                    // non last element of first level print |-
                    if(!(flags & F_VERBOSE)){ // without -v flag
                    printf("|-%s\n", elementList[i]->d_name);
                    snprintf(newPrefix, sizeof(newPrefix), "| ");  
                   }

                    else{ // v-flag ( already explained above )
                      combined_len = strlen(filename) + strlen("|-"); 
                      remaining_width = 54 - combined_len;
                      printf("|-%s%*s  %-10s:%-10s  %10ld  %8ld  %c\n",
                       filename,
                       remaining_width, "",
                       pw->pw_name,                
                       gr->gr_name,                
                       (long)statbuf.st_size,      
                       (long)statbuf.st_blocks,    
                      type);

                      snprintf(newPrefix, sizeof(newPrefix), "| ");
                    }


                }
            } 
            else {
                // lower levels
                if (i == elementCount - 1) {
                    // final element of level
                    if(!(flags & F_VERBOSE)){ // without -v flag
                    printf("%s`-%s\n", pstr, elementList[i]->d_name);
                    snprintf(newPrefix, sizeof(newPrefix), "%s  ", pstr);  
                    }
                    else{ //with -v flag (already explained)
                      combined_len = strlen(pstr) + strlen(filename) + strlen("`-"); 
                      remaining_width = 54 - combined_len;
                      printf("%s`-%s%*s  %-10s:%-10s  %10ld  %8ld  %c\n",
                      pstr,
                       filename,
                       remaining_width, "",
                       pw->pw_name,                
                       gr->gr_name,               
                       (long)statbuf.st_size,      
                       (long)statbuf.st_blocks,    
                      type);

                      snprintf(newPrefix, sizeof(newPrefix), "%s  ", pstr);
                    }

                } 
                else {
                    // not the final element
                    if(!(flags & F_VERBOSE)){ //witout v-flag
                    printf("%s|-%s\n", pstr, elementList[i]->d_name);
                    snprintf(newPrefix, sizeof(newPrefix), "%s| ", pstr); 
                    }
                    else{ //with -v flag (explained above)
                      combined_len = strlen(pstr) + strlen(filename) + strlen("|-"); 
                      remaining_width = 54 - combined_len;
                      printf("%s|-%s%*s  %-10s:%-10s  %10ld  %8ld  %c\n",
                      pstr,
                       filename,
                       remaining_width, "",
                       pw->pw_name,                
                       gr->gr_name,                
                       (long)statbuf.st_size,      
                       (long)statbuf.st_blocks,    
                      type);

                      snprintf(newPrefix, sizeof(newPrefix), "%s| ", pstr);
                    }

                }
            }

            // the reccursive process
            if (S_ISDIR(statbuf.st_mode)) {
                processDir(fullPath, newPrefix, stats, flags);
            }
        } 
        else {
            // the regular tree without the -t flag
            if(!(flags & F_VERBOSE)){ //if -v flag is not set
            printf("%s%s\n", pstr, elementList[i]->d_name);
            }
            else{  // if v flag is set (explained above)
              combined_len = strlen(pstr) + strlen(filename); 
              remaining_width = 54 - combined_len;
                      printf("%s%s%*s  %-10s:%-10s  %10ld  %8ld  %c\n",
                      pstr,
                       filename,
                       remaining_width, "",
                       pw->pw_name,                
                       gr->gr_name,                
                       (long)statbuf.st_size,      
                       (long)statbuf.st_blocks,   
                      type);
                      }

            // the recursive process
            if (S_ISDIR(statbuf.st_mode)) {
                char flatPrefix[512];
                snprintf(flatPrefix, sizeof(flatPrefix), "%s  ", pstr);  
                processDir(fullPath, flatPrefix, stats, flags);
            }
        }
        

        free(fullPath);
    }

    // freeing memory space
    for (int i = 0; i < elementCount; i++) {
        free(elementList[i]);
    }
    free(elementList);
    // close directory
    closedir(dir);
}


/// @brief print program syntax and an optional error message. Aborts the program with EXIT_FAILURE
///
/// @param argv0 command line argument 0 (executable)
/// @param error optional error (format) string (printf format) or NULL
/// @param ... parameter to the error format string
void syntax(const char *argv0, const char *error, ...)
{
  if (error) {
    va_list ap;

    va_start(ap, error);
    vfprintf(stderr, error, ap);
    va_end(ap);

    printf("\n\n");
  }

  assert(argv0 != NULL);

  fprintf(stderr, "Usage %s [-t] [-s] [-v] [-h] [path...]\n"
                  "Gather information about directory trees. If no path is given, the current directory\n"
                  "is analyzed.\n"
                  "\n"
                  "Options:\n"
                  " -t        print the directory tree (default if no other option specified)\n"
                  " -s        print summary of directories (total number of files, total file size, etc)\n"
                  " -v        print detailed information for each file. Turns on tree view.\n"
                  " -h        print this help\n"
                  " path...   list of space-separated paths (max %d). Default is the current directory.\n",
                  basename(argv0), MAX_DIR);

  exit(EXIT_FAILURE);
}


/// @brief program entry point
int main(int argc, char *argv[])
{
  //
  // default directory is the current directory (".")
  //
  const char CURDIR[] = ".";
  const char *directories[MAX_DIR];
  int   ndir = 0;

  struct summary tstat;
  struct summary dstat;

  unsigned int flags = 0;

  //
  // parse arguments
  //
  for (int i = 1; i < argc; i++) {
    if (argv[i][0] == '-') {
      // format: "-<flag>"
      if      (!strcmp(argv[i], "-t")) flags |= F_TREE;
      else if (!strcmp(argv[i], "-s")) flags |= F_SUMMARY;
      else if (!strcmp(argv[i], "-v")) flags |= F_VERBOSE;
      else if (!strcmp(argv[i], "-h")) syntax(argv[0], NULL);
      else syntax(argv[0], "Unrecognized option '%s'.", argv[i]);
    } else {
      // anything else is recognized as a directory
      if (ndir < MAX_DIR) {
        directories[ndir++] = argv[i];
      } else {
        printf("Warning: maximum number of directories exceeded, ignoring '%s'.\n", argv[i]);
      }
    }
  }

  if (ndir == 0) directories[ndir++] = CURDIR;

  const char *pstr;  // craeting the differnt space for fancy tree and normal tree

  memset(&tstat, 0, sizeof(tstat));

  // this is for the summory where is there are mutiple or 0 files, directories, pipes.... 
  for(int i = 0; i < ndir; i++){
     memset(&dstat, 0, sizeof(dstat));
     char fi[] = "files";
     char di[] = "directories";
     char li[] = "links";
     char pi[] = "pipes";
     char so[] = "sockets";


  // craeting the differnt space for fancy tree and normal tree
  if (flags & F_TREE) {
        pstr = "";  
    } else {
        pstr = "  ";  
    }

  // the difference in printing when just the summery flag is set off (-s) and if the -v flag is set as well
  if(flags & F_SUMMARY){
    printf("Name");
    if(flags & F_VERBOSE){
      printf("                                                        User:Group           Size    Blocks Type");
    }
    printf("\n----------------------------------------------------------------------------------------------------\n");
  }

  //run the code
  printf("%s\n",directories[i]);
  processDir(directories[i],  pstr, &dstat, flags);

  // changing what is printed for "files" to "file" if there is only 1 file for example
  if(dstat.files == 1){
    fi[4] = '\0';
  }
  if(dstat.dirs == 1){
    di[9] = 'y';
    di[10] = '\0';
  }
  if(dstat.links == 1){
    li[4] = '\0';
  }
  if(dstat.fifos == 1){
    pi[4] = '\0';
  }
  if(dstat.socks == 1){
    so[6] = '\0';
  }

  // agin printing fro just -s and if -v is also set
  if(flags & F_SUMMARY){
    printf("----------------------------------------------------------------------------------------------------\n");
    if(flags & F_VERBOSE){
      printf("%d %s, %d %s, %d %s, %d %s, and %d %s                           %llu        %llu\n",
    dstat.files, fi, dstat.dirs, di, dstat.links, li, dstat.fifos, pi, dstat.socks, so, dstat.size, dstat.blocks);
    }
    else{
    printf("%d %s, %d %s, %d %s, %d %s, and %d %s\n",
    dstat.files, fi, dstat.dirs, di, dstat.links, li, dstat.fifos, pi, dstat.socks, so);
    }
      printf("\n");

      // getting the total files,directories....
      tstat.files += dstat.files;
      tstat.dirs += dstat.dirs;
      tstat.links += dstat.links;
      tstat.fifos += dstat.fifos;
      tstat.socks += dstat.socks;
      tstat.size += dstat.size;
      tstat.blocks += dstat.blocks;
      

  }
}



  //
  // process each directory
  //
  // TODO
  //
  // Pseudo-code
  // - reset statistics (tstat)
  // - loop over all entries in 'directories' (number of entires stored in 'ndir')
  //   - reset statistics (dstat)
  //   - if F_SUMMARY flag set: print header
  //   - print directory name
  //   - call processDir() for the directory
  //   - if F_SUMMARY flag set: print summary & update statistics
  //...
  //
  // print grand total
  //
  if ((flags & F_SUMMARY) && (ndir > 1)) {
    printf("Analyzed %d directories:\n"
           "  total # of files:        %16d\n"
           "  total # of directories:  %16d\n"
           "  total # of links:        %16d\n"
           "  total # of pipes:        %16d\n"
           "  total # of sockets:      %16d\n",
           ndir, tstat.files, tstat.dirs, tstat.links, tstat.fifos, tstat.socks);

  

  if (flags & F_VERBOSE) {
      printf("  total file size:         %16llu\n"
             "  total # of blocks:       %16llu\n",
             tstat.size, tstat.blocks);
    }
  }

  //
  // that's all, folks!
  //
  return EXIT_SUCCESS;
}