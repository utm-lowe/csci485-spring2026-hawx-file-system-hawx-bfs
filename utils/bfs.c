#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include "fs.h"


typedef void (*cmd_fn)(int argc, const char **argv);

struct cmd_entry {
    const char *name;
    cmd_fn run;
    int nargs;
    const char *usage;
    const char *help;
};


// prototypes
void disk_write(bfs_blockno block, void *data);
void disk_read(bfs_blockno block, void *data);
static void usage(const char **argv);
static void usage_command(const struct cmd_entry *cmd, const char **argv);
static off_t disk_init(const char *fname);
static void disk_close(void);
static void ls(void);
static void cp(const char *src, const char *dest);
static void cat(const char *fname);
static void del(const char *fname);
static void help(void);
static const struct cmd_entry* lookup_command(const char *name);
static void cmd_help(int argc, const char **argv);
static void cmd_format(int argc, const char **argv);
static void cmd_ls(int argc, const char **argv);
static void cmd_cp(int argc, const char **argv);
static void cmd_cat(int argc, const char **argv);
static void cmd_del(int argc, const char **argv);
static void cmd_info(int argc, const char **argv);


// globals
static int disk = -1;
static off_t disk_size = 0;

static const struct cmd_entry command_table[] = {
    {"help",   cmd_help,   0, "help",         "This message"},
    {"format", cmd_format, 0, "format",       "Initialize a blank file system"},
    {"ls",     cmd_ls,     0, "ls",           "List the BFS directory contents."},
    {"cp",     cmd_cp,     2, "cp src dest",  "Add src file to the BFS file system under name dest."},
    {"cat",    cmd_cat,    1, "cat filename", "Dump a BFS file to stdout."},
    {"del",    cmd_del,    1, "del filename", "Delete the file from the file system."},
    {"info",   cmd_info,   0, "info",         "Display disk information"},
};


int main(int argc, const char **argv) 
{
    int cmd_argc;
    const struct cmd_entry *cmd;
    struct bfs_handle h;

    // Basic CLI shape: program, disk image, command.
    if(argc < 3) {
        usage(argv);
    }

    // Open disk image once. All command handlers rely on disk_* callbacks.
    disk_size = disk_init(argv[1]);
    if(disk_size <= 0) {
        fprintf(stderr, "Unable to use this disk image.\n");
        exit(EXIT_FAILURE);
    }

    // Resolve command metadata, validate argument count, then dispatch.
    cmd = lookup_command(argv[2]);
    if(!cmd) {
        usage(argv);
    }

    cmd_argc = argc - 3;
    if(cmd_argc != cmd->nargs) {
        usage_command(cmd, argv);
    }
    cmd->run(cmd_argc, argv + 3);

    // Report final filesystem summary after every command.
    h = bfs_get_handle();
    if(h.valid) {
        fprintf(stderr, "Disk blocks: %u used: %u free: %u\n", 
                h.sb.size, h.sb.used, h.sb.size-h.sb.used);
    } else {
        fprintf(stderr, "No valid filesystem found on image\n");
    }

    // Always close the image before exiting.
    disk_close();
}

// Print generic usage/help and exit with failure
//   argv - Program argument vector
// Returns nothing (always exits)
// print a usage message and exit the program with error
static void usage(const char **argv)
{
    // Generic command-level usage.
    fprintf(stderr, "\nUsage: %s disk-image <command> [args]\n\n", argv[0]);
    help();
    exit(EXIT_FAILURE);
}

// Print command-specific usage/help and exit with failure
//   cmd  - Command table entry for usage text
//   argv - Program argument vector
// Returns nothing (always exits)d exit with error
static void usage_command(const struct cmd_entry *cmd, const char **argv)
{
    // Per-command usage line pulled from command table metadata.
    fprintf(stderr, "\nUsage: %s disk-image %s\n\n", argv[0], cmd->usage);
    help();
    exit(EXIT_FAILURE);
}

// Look up a command by name in the dispatch table
//   name - Command name string
// Returns pointer to command entry on success, 0 if not found
static const struct cmd_entry* lookup_command(const char *name)
{
    int i;
    int ncmd = sizeof(command_table) / sizeof(command_table[0]);

    // Linear scan is fine here: command set is tiny and fixed.
    for(i = 0; i < ncmd; i++) {
        if(strcmp(command_table[i].name, name) == 0) {
            return &command_table[i];
        }
    }

    return 0;
}


// Run the help command
//   argc - Number of command arguments
//   argv - Command argument vector
// Returns nothing
static void cmd_help(int argc, const char **argv)
{
    // Wrapper keeps a uniform command function signature.
    (void) argc;
    (void) argv;

    help();
}

// Run the format command
//   argc - Number of command arguments
//   argv - Command argument vector
// Returns nothing
static void cmd_format(int argc, const char **argv)
{
    (void) argc;
    (void) argv;

    // Format full disk image in block units.
    bfs_format((bfs_blockno) (disk_size / BSIZE));
}

// Run the ls command
//   argc - Number of command arguments
//   argv - Command argument vector
// Returns nothing
static void cmd_ls(int argc, const char **argv)
{
    (void) argc;
    (void) argv;

    ls();
}

// Run the cp command
//   argc - Number of command arguments
//   argv - Command argument vector (src, dest)
// Returns nothing
static void cmd_cp(int argc, const char **argv)
{
    const char *dest;

    (void) argc;

    // "cp src ." maps to "cp src src" for convenience.
    dest = strcmp(argv[1], ".") == 0 ? argv[0] : argv[1];
    cp(argv[0], dest);
}

// Run the cat command
//   argc - Number of command arguments
//   argv - Command argument vector (filename)
// Returns nothing
static void cmd_cat(int argc, const char **argv)
{
    (void) argc;

    cat(argv[0]);
}

// Run the del command
//   argc - Number of command arguments
//   argv - Command argument vector (filename)
// Returns nothing
static void cmd_del(int argc, const char **argv)
{
    (void) argc;

    del(argv[0]);
}

// Run the info command
//   argc - Number of command arguments
//   argv - Command argument vector
// Returns nothing
static void cmd_info(int argc, const char **argv)
{
    // Intentional no-op: summary is printed by main after dispatch.
    (void) argc;
    (void) argv;
}

// Open the disk image and determine its byte size
//   fname - Path to disk image file
// Returns size in bytes on success, -1 on failure
static off_t disk_init(const char *fname)
{
    off_t size;

    // Open image read/write so BFS metadata and blocks can be modified.
    disk = open(fname, O_RDWR, 0666);
    if (disk == -1) {
        perror("open");
        return -1;
    }

    // Determine total image size and rewind to offset 0.
    size = lseek(disk, 0, SEEK_END);
    if(size < 0 || lseek(disk, 0, SEEK_SET) < 0) {
        perror("lseek");
        close(disk);
        disk = -1;
        return -1;
    }

    return size;
}


// Write one filesystem block to the backing disk image
//   block - Block number to write
//   data  - Buffer containing BSIZE bytes
// Returns nothing (exits on I/O failure)
void disk_write(bfs_blockno block, void *data)
{
    ssize_t n;
    size_t written = 0;
    char *buf = (char*) data;

    // Position to block start before writing.
    if(lseek(disk, (off_t) block * BSIZE, SEEK_SET) < 0) {
        perror("lseek");
        exit(EXIT_FAILURE);
    }

    // Complete short writes until the whole block is persisted.
    while(written < BSIZE) {
        n = write(disk, buf + written, BSIZE - written);
        if(n <= 0) {
            perror("write");
            exit(EXIT_FAILURE);
        }
        written += (size_t) n;
    }
}


// Read one filesystem block from the backing disk image
//   block - Block number to read
//   data  - Destination buffer of BSIZE bytes
// Returns nothing (exits on I/O failure)
void disk_read(bfs_blockno block, void *data)
{
    ssize_t n;
    size_t got = 0;
    char *buf = (char*) data;

    // Position to block start before reading.
    if(lseek(disk, (off_t) block * BSIZE, SEEK_SET) < 0) {
        perror("lseek");
        exit(EXIT_FAILURE);
    }

    // Complete short reads until the full block is loaded.
    while(got < BSIZE) {
        n = read(disk, buf + got, BSIZE - got);
        if(n <= 0) {
            perror("read");
            exit(EXIT_FAILURE);
        }
        got += (size_t) n;
    }
}


// Close the currently open disk image
// Returns nothing
static void disk_close(void)
{
    // Guard against repeated close calls.
    if(disk >= 0) {
        close(disk);
        disk = -1;
    }
}


// List file names in the BFS directory
// Returns nothing
static void ls(void)
{
    struct bfs_file_entry file;
    struct bfs_handle h;
    struct bfs_dir_cursor dir;

    // Acquire and validate filesystem handle.
    h = bfs_get_handle();
    if(!h.valid) return;

    // Iterate directory entries and print only in-use file names.
    dir = bfs_dir_open(&h);

    file = bfs_dir_read(&dir);
    while(file.inuse) {
        printf("%s\n", file.name);
	    file = bfs_dir_read(&dir);
    }
}


// Copy a host file into the BFS image
//   src  - Host source filename
//   dest - Destination filename in BFS
// Returns nothing
static void cp(const char *src, const char *dest)
{
    int fd = open(src, O_RDONLY);
    struct bfs_file_cursor fc;
    struct bfs_handle h;
    unsigned char buf[BSIZE];
    ssize_t size;

    if(fd < 0) {
        perror("open");
        return;
    }

    // Open destination file in BFS write mode.
    h = bfs_get_handle();
    if(!h.valid) {
        close(fd);
        return;
    }
    fc = bfs_open(&h, dest, 'w');

    // Stream source bytes into BFS one block at a time.
    do {
        size = read(fd, buf, BSIZE);
        if(size > 0) {
            bfs_write_block(&fc, buf, size);
        }
    } while(size > 0);

    // Close both source descriptor and BFS file cursor.
    close(fd);
    bfs_close(&fc);
}

// Dump a BFS file's contents to stdout
//   fname - Filename in BFS
// Returns nothing
static void cat(const char *fname)
{
    unsigned char buf[BSIZE];
    struct bfs_file_cursor fc;
    struct bfs_handle h;
    int size;

    // Open source file in BFS read mode.
    h = bfs_get_handle();
    if(!h.valid) return;
    fc = bfs_open(&h, fname, 'r');

    // Report missing file using the BFS inuse sentinel.
    if(fc.entry.inuse == 0) {
        fprintf(stderr, "%s not found on disk image\n", fname);
        return;
    }

    // Read and emit file contents block-by-block.
    do {
        size = bfs_read_block(&fc, buf);
        if(size>0) {
            ssize_t n = write(STDOUT_FILENO, buf, (size_t) size);
            if(n != size) {
                perror("write");
                return;
            }
        }
    } while(size > 0);

    // No-op for reads, but call for consistent cursor lifecycle.
    bfs_close(&fc);
}

// Delete a file from BFS
//   fname - Filename in BFS
// Returns nothing
static void del(const char *fname) 
{
    struct bfs_handle h = bfs_get_handle();
    
    // Refuse delete if image has no valid BFS metadata.
    if(!h.valid) return;

    // Forward delete status to user.
    if(bfs_delete(&h, fname) == 0) {
        fprintf(stderr, "%s deleted successfully.\n", fname);
    } else {
        fprintf(stderr, "%s failed to delete\n", fname);
    }
}

// Print command help for all supported commands
// Returns nothing
static void help(void)
{
    int i;
    int ncmd = sizeof(command_table) / sizeof(command_table[0]);

    // Render help directly from command table metadata.
    fprintf(stderr, "Commands\n============\n");
    for(i = 0; i < ncmd; i++) {
        fprintf(stderr, "%-12s %s\n", command_table[i].usage, command_table[i].help);
    }
    fprintf(stderr, "\n");
}
