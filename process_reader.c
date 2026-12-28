#include <stdio.h>      // For reading files in /proc and printing (fopen, fread, sscanf, printf)
#include <stdlib.h>     // Not used yet
#include <stdbool.h>    // For the bool type
#include <string.h>     // For strstr() and strrchr(), to find the data inside the text
#include <time.h>       // Not used yet

/* System & Process Handling */
#include <unistd.h>     // Not used yet
#include <dirent.h>     // For directory navigation (opening and reading /proc)
#include <sys/types.h>  // Not used yet
#include <signal.h>     // Not used yet
#include <errno.h>      // For errno, to detect readdir errors

/* Utility & Parsing */
#include <ctype.h>      // For isdigit() to verify if a folder name is a PID
#include <fcntl.h>      // Not used yet


// Function called once per PID: returns true to continue, false to stop the iteration
// "it" is a generic iterator to pass extra data to the callback (NULL if not needed)
typedef bool (*pid_callback_t)(const char *pid, void *it);

// A /proc entry is a process only if its name is made of digits
static bool is_pid(const char *name){
    if(name[0] == '\0'){
        return false;
    }

    for(const char *p = name; *p; p++){
        if(!isdigit((unsigned char)*p)){
            return false;
        }   
    }

    return true; 
}

// Opens /proc and calls ptr on every valid PID
// Returns false if /proc can't be read or contains no process
static bool iterate_pids(pid_callback_t ptr, void *it){
    // open process directory
    DIR *dir_ptr = opendir("/proc");

    if(dir_ptr == NULL){
        perror("Something happened in [opendir(/proc)]");
        return false;
    }
    
    bool success = true;  // false if reading /proc fails
    int counter = 0;    // number of PIDs found

    while(1){
        // readdir returns NULL both at the end and on error: only errors set errno
        errno = 0;
        struct dirent *entry = readdir(dir_ptr);

        if(entry == NULL){
            if(errno != 0){     // real error, not the end of the directory
                perror("Something happened in [readdir(/proc)]");
                success = false;
            }
            break;
        }
        // not a process
        if(!is_pid(entry->d_name)){
            continue;
        }

        counter++;

        // the callback asked to stop
        if(!ptr(entry->d_name, it)){
            break;
        }
    }

    closedir(dir_ptr);

    // directory read correctly, but without any PID
    if(success && counter == 0){
        fprintf(stderr, "No process found\n");
        success = false;
    }

    return success;
}


// Reads the start of /proc/<pid>/<file> into buf, as a string
// Returns false if the process ended
static bool read_process(const char *pid, const char *file, char *buf, size_t size){
    char path[300];
    snprintf(path, sizeof(path),  "/proc/%s/%s", pid, file);

    FILE *f = fopen(path, "r");
    if(f == NULL){
        return false;
    }

    size_t len = fread(buf, 1, size-1, f);
    fclose(f);
    buf[len] = '\0';

    return len > 0;     // 0 bytes: process ended between fopen and fread
}

// Reads name and resident memory (kB) of a process
// Returns false if the process ended
static bool read_RAM(const char *pid, char name[64], long *rss_kb){
    char buf[4096];

    if(!read_process(pid, "status", buf, sizeof(buf))){
        return false;
    }

    sscanf(buf, "Name:%*[\t]%63[^\n]", name);   // Name is always the first line

    *rss_kb = 0;  // stays 0 for kernel threads and zombies, which have no VmRSS line

    char *p = strstr(buf, "\nVmRSS:");  // strstr: finds the first occurrence of a string, returns a pointer to it (NULL if missing)

    if(p != NULL){
        sscanf(p, "\nVmRSS: %ld", rss_kb);
    }

    return true;
}

// Reads the total CPU time (user + kernel) of a process, in clock ticks
// Returns false if the process ended or the file can't be parsed
static bool read_CPU(const char *pid, unsigned long *ticks){
    char buf[512];

    if(!read_process(pid, "stat", buf, sizeof(buf))){
        return false;
    }

    // the name is in parentheses and may contain spaces or ')': start after the last one
    char *p = strrchr(buf, ')');    // strrchr: finds the last occurrence of a character, returns a pointer to it (NULL if missing)
    if(p == NULL){
        return false;
    }

    // skip fields 3-13, then read utime (14) and stime (15)
    unsigned long utime, stime;
    if(sscanf(p + 1, " %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &utime, &stime) != 2){
        return false;
    }

    *ticks = utime + stime;
    return true;    
}

// Callback: prints PID, name, RAM and CPU ticks of a process
static bool print_process(const char *pid, void *it){
    (void)it;   // avoids the unused parameter warning

    char name[64] = "unknown";
    long rss_kb;
    unsigned long ticks;

    if(!read_RAM(pid, name, &rss_kb) || !read_CPU(pid, &ticks)){
        return true;    // process ended: skip it and go on
    }

    printf("PID: %s  %s  %ld kB  %lu ticks\n", pid, name, rss_kb, ticks);
    return true;
}

int main(void){
    // a non-zero exit code tells the shell that something failed
    if(!iterate_pids(print_process, NULL)){
        return 1;
    }
    return 0;
}
