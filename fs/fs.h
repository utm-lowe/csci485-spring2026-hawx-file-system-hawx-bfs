/*
 * This is a set of library functions which implement BFS, the Brittle File
 * System. BFS is a dim shadow of FAT, being paired down to its bare minimums
 * so that you can learn how a file system works. It would be unwise to put
 * this system on a real disk, but it will suit our experimental purposes 
 * nicely.
 * 
 * Volume Layout
 * +-------+-------------+---------+---------------------+
 * | Super | Block Chain | 1st dir | Data                |
 * | Block | Table       | block   |                     |
 * +-------+-------------+---------+---------------------+
 * 0       1             dblock    dblock + 1            end
 */
#ifndef FS_H
#define FS_H
#include "fstypes.h"


/**************************************************
 * Disk Interface Function Prototypes
 * NOTE: These functions are implemented outside of
 *       the library. That way this library can 
 *       be used to interface with bfs in both 
 *       disk image utilities and an operating 
 *       system.
 **************************************************/

// Write the data block to the disk
//   block - block number
//   data  - A data buffer of BSIZE bytes
void disk_write(bfs_blockno block, void *data);

// Read the data block from the disk
//   block - block number
//   data  - A data buffer of BSIZE bytes
void disk_read(bfs_blockno block, void *data);


/**************************************************
 * Filesystem API
 **************************************************/

// Create a BFS volume of the given size
//   size - Size of the volume in blocks
// Returns 0 on success, -1 on failure
// NOTE: bfs_format creates a volume from scratch. This would invalidate any
//       bfs_handles, and so bfs_get_handle must be called to acquire a valid
//       handle if further operations are desired.
int bfs_format(bfs_blockno size);

 // Get a handle to the bfs system
 // Returns a handle to the bfs system
struct bfs_handle bfs_get_handle(void);

// Open a file cursor
//   h     - handle of the filesystem
//   fname - File name
//   mode  - r: read, w: write
// Returns a file cursor. The file entry's "inuse" will be set to 0 on failure
struct bfs_file_cursor bfs_open(struct bfs_handle *h, const char* fname, char mode);

// Write a block to the file
//   file - The file cursor to write to
//   data - The data buffer to write
//   size - <= BSIZE, should be BSIZE on all but the last block
// Returns bytes written on success, -1 on failure
int bfs_write_block(struct bfs_file_cursor *file, void *data, unsigned int size);

// Read a block from the file
//   file - The file cursor to read from
//   data - The data buffer to read into
// Returns bytes read on success, -1 on failure
int bfs_read_block(struct bfs_file_cursor *file, void *data);

// Close the file cursor, finalizing any data as needed.
// This writes the EOC on the file's block chain table entries. It also flushes
// any dirty caches. The file entry is written to the directory if we are 
// writing.
void bfs_close(struct bfs_file_cursor *file);

// Delete a file
//   h     - Handle of the file system
//   fname - Filename
// Returns 0 on success, -1 on failure
int bfs_delete(struct bfs_handle *h, const char* fname);

// Open a directory cursor for reading
//   h - handle of the filesystem
// Returns a cursor to the beginning of the directory
struct bfs_dir_cursor bfs_dir_open(struct bfs_handle *h);

// Read the next file entry from the directory (read-only)
//  dir - Directory we are reading
// Returns a file entry. The "inuse" field will be set to 0 to indicate the end
struct bfs_file_entry bfs_dir_read(struct bfs_dir_cursor *dir);
#endif