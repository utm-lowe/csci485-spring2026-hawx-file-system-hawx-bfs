#ifndef FSTYPES_H
#define FSTYPES_H

#define BSIZE          1024
#define BFS_ENTRY_SIZE 32
#define BFS_NENTRY     (BSIZE / BFS_ENTRY_SIZE)
#define BFS_BNOSIZE    4
#define BFS_NCTBLOCKS  (BSIZE / BFS_BNOSIZE)
#define BFS_FREE       0x00
#define BFS_EOC        0xFFFFFFFF
#define BFS_MAGIC      0xBF5BF52A

/**************************************************
 * Disk structures (packed for efficient storage)
 **************************************************/
typedef unsigned int bfs_blockno;

// Superblock
struct __attribute__((__packed__)) bfs_superblock
{
  unsigned int magic;   // The magic number
  unsigned int size;    // Size of volume in blocks
  unsigned int used;    // Number of used blocks
  bfs_blockno  dblock;  // First directory block
};


// File entry in the directory
struct __attribute__((__packed__)) bfs_file_entry
{
  bfs_blockno fblock;   // First block of the file
  unsigned int size;    // Size of the file in bytes
  char name[23];        // Name of the file (null terminated)
  unsigned char inuse;  // 0 - File entry is free, 1 - File entry is used
};


/**************************************************
 * Memory Structures
 **************************************************/

// Handle for the brittle file system
struct bfs_handle 
{
  struct bfs_superblock sb;               // superblock of the file system
  unsigned int table_seg[BFS_NCTBLOCKS];  // Segment of the block chain table
  bfs_blockno  cur;                       // The current bct block number
  bfs_blockno  next;                      // The next bct block number
  int dirty;                              // 0 - clean 1 - dirty
  int valid;                              // 0 - invalid fs 1 - valid fs
};

// File cursor
struct bfs_file_cursor
{
  struct bfs_handle *h;         // File system handle
  struct bfs_file_entry entry;  // The file entry of the open file
  unsigned char data[BSIZE];    // The data in the current block
  bfs_blockno cur;              // The current block number
  bfs_blockno next;             // The next block in the chain
  char mode;                    // r - read w - write
  unsigned int pos;             // position in bytes
};


// Directory cursor
struct bfs_dir_cursor
{
  struct bfs_handle *h;                       // File system handle
  struct bfs_file_entry entries[BFS_NENTRY];  // Entries in current block
  bfs_blockno cur;                            // The current block number
  bfs_blockno next;                           // The next block number
  unsigned int pos;                           // Index of the next entry
};
#endif