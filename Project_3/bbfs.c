/*
  Big Brother File System
  Copyright (C) 2012 Joseph J. Pfeiffer, Jr., Ph.D. <pfeiffer@cs.nmsu.edu>

  This program can be distributed under the terms of the GNU GPLv3.
  See the file COPYING.

  This code is derived from function prototypes found /usr/include/fuse/fuse.h
  Copyright (C) 2001-2007  Miklos Szeredi <miklos@szeredi.hu>
  His code is licensed under the LGPLv2.
  A copy of that code is included in the file fuse.h
  
  The point of this FUSE filesystem is to provide an introduction to
  FUSE.  It was my first FUSE filesystem as I got to know the
  software; hopefully, the comments in this code will help people who
  follow later to get a gentler introduction.

  This might be called a no-op filesystem:  it doesn't impose
  filesystem semantics on top of any other existing structure.  It
  simply reports the requests that come in, and passes them to an
  underlying filesystem.  The information is saved in a logfile named
  bbfs.log, in the directory from which you run bbfs.
*/
#include "config.h"
#include "params.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fuse.h>
#include <libgen.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <string.h>

#ifdef HAVE_SYS_XATTR_H
#include <sys/xattr.h>
#endif

#include "log.h"
#define M 4096

//#define ORIGINAL
////////////////////////////////////////////////////////////
///| structs and statics |/////////////////////////////////
///////////////////////////////////////////////////////////


// struct to represent a block with 3 fields the hash code and a ptr to this
// block(FILE).
typedef struct block 
{
  FILE *ptr_to_block;
  long hash_code;
  char name[16];

} block;



// a list that creates the file by taking all the blocks and put them in correct
// order
typedef struct list_of_blocks 
{
  block *ptr_to_block;
  struct list_of_blocks *next;

} list_of_blocks;


// represents the file inode with inode number the ptr position
typedef struct file_struct 
{
  list_of_blocks *head;  // ptr to the first block of the file
  time_t time;
  char name[PATH_MAX]; 
  off_t size;

} file_struct;



static file_struct files[10];
static block block_array[160];
int size_barray = 0;







//  All the paths I see are relative to the root of the mounted
//  filesystem.  In order to get to the underlying filesystem, I need to
//  have the mountpoint.  I'll save it away early on in main(), and then
//  whenever I need a path for something I'll call this to construct
//  it.
static void bb_fullpath(char fpath[PATH_MAX], const char *path)
{
    strcpy(fpath, BB_DATA->rootdir);
    strncat(fpath, path, PATH_MAX); // ridiculously long paths will
				    // break here

    log_msg("    bb_fullpath:  rootdir = \"%s\", path = \"%s\", fpath = \"%s\"\n",
	    BB_DATA->rootdir, path, fpath);
}

///////////////////////////////////////////////////////////
//
// Prototypes for all these functions, and the C-style comments,
// come from /usr/include/fuse.h
//
/** Get file attributes.
 *
 * Similar to stat().  The 'st_dev' and 'st_blksize' fields are
 * ignored.  The 'st_ino' field is ignored except if the 'use_ino'
 * mount option is given.
 */
int bb_getattr(const char *path, struct stat *statbuf)
{
    int retstat;
    char fpath[PATH_MAX];
    
    log_msg("\nbb_getattr(path=\"%s\", statbuf=0x%08x)\n",
	  path, statbuf);
    bb_fullpath(fpath, path);

    retstat = log_syscall("lstat", lstat(fpath, statbuf), 0);
    
    log_stat(statbuf);
    
    return retstat;
}

/** Read the target of a symbolic link
 *
 * The buffer should be filled with a null terminated string.  The
 * buffer size argument includes the space for the terminating
 * null character.  If the linkname is too long to fit in the
 * buffer, it should be truncated.  The return value should be 0
 * for success.
 */
// Note the system readlink() will truncate and lose the terminating
// null.  So, the size passed to to the system readlink() must be one
// less than the size passed to bb_readlink()
// bb_readlink() code by Bernardo F Costa (thanks!)
int bb_readlink(const char *path, char *link, size_t size)
{
    int retstat;
    char fpath[PATH_MAX];
    
    log_msg("\nbb_readlink(path=\"%s\", link=\"%s\", size=%d)\n",
	  path, link, size);
    bb_fullpath(fpath, path);

    retstat = log_syscall("readlink", readlink(fpath, link, size - 1), 0);
    if (retstat >= 0) {
	link[retstat] = '\0';
	retstat = 0;
	log_msg("    link=\"%s\"\n", link);
    }
    
    return retstat;
}

/** Create a file node
 *
 * There is no create() operation, mknod() will be called for
 * creation of all non-directory, non-symlink nodes.
 */
// shouldn't that comment be "if" there is no.... ?
int bb_mknod(const char *path, mode_t mode, dev_t dev)
{
    int retstat;
    char fpath[PATH_MAX];
    
    log_msg("\nbb_mknod(path=\"%s\", mode=0%3o, dev=%lld)\n",
	  path, mode, dev);
    bb_fullpath(fpath, path);
    
    // On Linux this could just be 'mknod(path, mode, dev)' but this
    // tries to be be more portable by honoring the quote in the Linux
    // mknod man page stating the only portable use of mknod() is to
    // make a fifo, but saying it should never actually be used for
    // that.
    if (S_ISREG(mode)) {
	retstat = log_syscall("open", open(fpath, O_CREAT | O_EXCL | O_WRONLY, mode), 0);
	if (retstat >= 0)
	    retstat = log_syscall("close", close(retstat), 0);
    } else
	if (S_ISFIFO(mode))
	    retstat = log_syscall("mkfifo", mkfifo(fpath, mode), 0);
	else
	    retstat = log_syscall("mknod", mknod(fpath, mode, dev), 0);
    

    log_msg("retstat = %d\n", retstat);
    return retstat;
}

/** Create a directory */
int bb_mkdir(const char *path, mode_t mode)
{
    char fpath[PATH_MAX];
    
    log_msg("\nbb_mkdir(path=\"%s\", mode=0%3o)\n",
	    path, mode);
    bb_fullpath(fpath, path);

    return log_syscall("mkdir", mkdir(fpath, mode), 0);
}

/** Remove a file */
int bb_unlink(const char *path)
{
    char fpath[PATH_MAX];
    
    log_msg("bb_unlink(path=\"%s\")\n",
	    path);
    bb_fullpath(fpath, path);

    return log_syscall("unlink", unlink(fpath), 0);
}

/** Remove a directory */
int bb_rmdir(const char *path)
{
    char fpath[PATH_MAX];
    
    log_msg("bb_rmdir(path=\"%s\")\n",
	    path);
    bb_fullpath(fpath, path);

    return log_syscall("rmdir", rmdir(fpath), 0);
}

/** Create a symbolic link */
// The parameters here are a little bit confusing, but do correspond
// to the symlink() system call.  The 'path' is where the link points,
// while the 'link' is the link itself.  So we need to leave the path
// unaltered, but insert the link into the mounted directory.
int bb_symlink(const char *path, const char *link)
{
    char flink[PATH_MAX];
    
    log_msg("\nbb_symlink(path=\"%s\", link=\"%s\")\n",
	    path, link);
    bb_fullpath(flink, link);

    return log_syscall("symlink", symlink(path, flink), 0);
}

/** Rename a file */
// both path and newpath are fs-relative
int bb_rename(const char *path, const char *newpath)
{
    char fpath[PATH_MAX];
    char fnewpath[PATH_MAX];
    
    log_msg("\nbb_rename(fpath=\"%s\", newpath=\"%s\")\n",
	    path, newpath);
    bb_fullpath(fpath, path);
    bb_fullpath(fnewpath, newpath);

    return log_syscall("rename", rename(fpath, fnewpath), 0);
}

/** Create a hard link to a file */
int bb_link(const char *path, const char *newpath)
{
    char fpath[PATH_MAX], fnewpath[PATH_MAX];
    
    log_msg("\nbb_link(path=\"%s\", newpath=\"%s\")\n",
	    path, newpath);
    bb_fullpath(fpath, path);
    bb_fullpath(fnewpath, newpath);

    return log_syscall("link", link(fpath, fnewpath), 0);
}

/** Change the permission bits of a file */
int bb_chmod(const char *path, mode_t mode)
{
    char fpath[PATH_MAX];
    
    log_msg("\nbb_chmod(fpath=\"%s\", mode=0%03o)\n",
	    path, mode);
    bb_fullpath(fpath, path);

    return log_syscall("chmod", chmod(fpath, mode), 0);
}

/** Change the owner and group of a file */
int bb_chown(const char *path, uid_t uid, gid_t gid)
  
{
    char fpath[PATH_MAX];
    
    log_msg("\nbb_chown(path=\"%s\", uid=%d, gid=%d)\n",
	    path, uid, gid);
    bb_fullpath(fpath, path);

    return log_syscall("chown", chown(fpath, uid, gid), 0);
}

/** Change the size of a file */
int bb_truncate(const char *path, off_t newsize)
{
    char fpath[PATH_MAX];
    
    log_msg("\nbb_truncate(path=\"%s\", newsize=%lld)\n",
	    path, newsize);
    bb_fullpath(fpath, path);

    return log_syscall("truncate", truncate(fpath, newsize), 0);
}

/** Change the access and/or modification times of a file */
/* note -- I'll want to change this as soon as 2.6 is in debian testing */
int bb_utime(const char *path, struct utimbuf *ubuf)
{
    char fpath[PATH_MAX];
    
    log_msg("\nbb_utime(path=\"%s\", ubuf=0x%08x)\n",
	    path, ubuf);
    bb_fullpath(fpath, path);

    return log_syscall("utime", utime(fpath, ubuf), 0);
}

/** File open operation
 *
 * No creation, or truncation flags (O_CREAT, O_EXCL, O_TRUNC)
 * will be passed to open().  Open should check if the operation
 * is permitted for the given flags.  Optionally open may also
 * return an arbitrary filehandle in the fuse_file_info structure,
 * which will be passed to all file operations.
 *
 * Changed in version 2.2
 */
int bb_open(const char *path, struct fuse_file_info *fi)
{
    int retstat = 0;
    int fd;
    char fpath[PATH_MAX];
    
    log_msg("\nbb_open(path\"%s\", fi=0x%08x)\n",
	    path, fi);
    bb_fullpath(fpath, path);
    
    // if the open call succeeds, my retstat is the file descriptor,
    // else it's -errno.  I'm making sure that in that case the saved
    // file descriptor is exactly -1.
    fd = log_syscall("open", open(fpath, fi->flags), 0);
    if (fd < 0)
	retstat = log_error("open");
	
    fi->fh = fd;

    log_fi(fi);
    
    return retstat;
}

/** Read data from an open file
 *
 * Read should return exactly the number of bytes requested except
 * on EOF or error, otherwise the rest of the data will be
 * substituted with zeroes.  An exception to this is when the
 * 'direct_io' mount option is specified, in which case the return
 * value of the read system call will reflect the return value of
 * this operation.
 *
 * Changed in version 2.2
 */
// I don't fully understand the documentation above -- it doesn't
// match the documentation for the read() system call which says it
// can return with anything up to the amount of data requested. nor
// with the fusexmp code which returns the amount of data also
// returned by read.
int bb_read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi)
{
    int retstat = 0;
    
    log_msg("\nbb_read(path=\"%s\", buf=0x%08x, size=%d, offset=%lld, fi=0x%08x)\n",
	    path, buf, size, offset, fi);
    // no need to get fpath on this one, since I work from fi->fh not the path
    log_fi(fi);

    return log_syscall("pread", pread(fi->fh, buf, size, offset), 0);
}

/** Write data to an open file
 *
 * Write should return exactly the number of bytes requested
 * except on error.  An exception to this is when the 'direct_io'
 * mount option is specified (see read operation).
 *
 * Changed in version 2.2
 */
// As  with read(), the documentation above is inconsistent with the
// documentation for the write() system call.
int bb_write(const char *path, const char *buf, size_t size, off_t offset,
	     struct fuse_file_info *fi)
{
    int retstat = 0;
    
    log_msg("\nbb_write(path=\"%s\", buf=0x%08x, size=%d, offset=%lld, fi=0x%08x)\n",
	    path, buf, size, offset, fi
	    );
    // no need to get fpath on this one, since I work from fi->fh not the path
    log_fi(fi);

    return log_syscall("pwrite", pwrite(fi->fh, buf, size, offset), 0);
}

/** Get file system statistics
 *
 * The 'f_frsize', 'f_favail', 'f_fsid' and 'f_flag' fields are ignored
 *
 * Replaced 'struct statfs' parameter with 'struct statvfs' in
 * version 2.5
 */
int bb_statfs(const char *path, struct statvfs *statv)
{
    int retstat = 0;
    char fpath[PATH_MAX];
    
    log_msg("\nbb_statfs(path=\"%s\", statv=0x%08x)\n",
	    path, statv);
    bb_fullpath(fpath, path);
    
    // get stats for underlying filesystem
    retstat = log_syscall("statvfs", statvfs(fpath, statv), 0);
    
    log_statvfs(statv);
    
    return retstat;
}

/** Possibly flush cached data
 *
 * BIG NOTE: This is not equivalent to fsync().  It's not a
 * request to sync dirty data.
 *
 * Flush is called on each close() of a file descriptor.  So if a
 * filesystem wants to return write errors in close() and the file
 * has cached dirty data, this is a good place to write back data
 * and return any errors.  Since many applications ignore close()
 * errors this is not always useful.
 *
 * NOTE: The flush() method may be called more than once for each
 * open().  This happens if more than one file descriptor refers
 * to an opened file due to dup(), dup2() or fork() calls.  It is
 * not possible to determine if a flush is final, so each flush
 * should be treated equally.  Multiple write-flush sequences are
 * relatively rare, so this shouldn't be a problem.
 *
 * Filesystems shouldn't assume that flush will always be called
 * after some writes, or that if will be called at all.
 *
 * Changed in version 2.2
 */
// this is a no-op in BBFS.  It just logs the call and returns success
int bb_flush(const char *path, struct fuse_file_info *fi)
{
    log_msg("\nbb_flush(path=\"%s\", fi=0x%08x)\n", path, fi);
    // no need to get fpath on this one, since I work from fi->fh not the path
    log_fi(fi);
	
    return 0;
}

/** Release an open file
 *
 * Release is called when there are no more references to an open
 * file: all file descriptors are closed and all memory mappings
 * are unmapped.
 *
 * For every open() call there will be exactly one release() call
 * with the same flags and file descriptor.  It is possible to
 * have a file opened more than once, in which case only the last
 * release will mean, that no more reads/writes will happen on the
 * file.  The return value of release is ignored.
 *
 * Changed in version 2.2
 */
int bb_release(const char *path, struct fuse_file_info *fi)
{
    log_msg("\nbb_release(path=\"%s\", fi=0x%08x)\n",
	  path, fi);
    log_fi(fi);

    // We need to close the file.  Had we allocated any resources
    // (buffers etc) we'd need to free them here as well.
#ifdef ORIGINAL
    return log_syscall("close", close(fi->fh), 0);
#else
    return 0; //little hack
#endif
}

/** Synchronize file contents
 *
 * If the datasync parameter is non-zero, then only the user data
 * should be flushed, not the meta data.
 *
 * Changed in version 2.2
 */
int bb_fsync(const char *path, int datasync, struct fuse_file_info *fi)
{
    log_msg("\nbb_fsync(path=\"%s\", datasync=%d, fi=0x%08x)\n",
	    path, datasync, fi);
    log_fi(fi);
    
    // some unix-like systems (notably freebsd) don't have a datasync call
#ifdef HAVE_FDATASYNC
    if (datasync)
	return log_syscall("fdatasync", fdatasync(fi->fh), 0);
    else
#endif	
	return log_syscall("fsync", fsync(fi->fh), 0);
}

#ifdef HAVE_SYS_XATTR_H
/** Note that my implementations of the various xattr functions use
    the 'l-' versions of the functions (eg bb_setxattr() calls
    lsetxattr() not setxattr(), etc).  This is because it appears any
    symbolic links are resolved before the actual call takes place, so
    I only need to use the system-provided calls that don't follow
    them */

/** Set extended attributes */
int bb_setxattr(const char *path, const char *name, const char *value, size_t size, int flags)
{
    char fpath[PATH_MAX];
    
    log_msg("\nbb_setxattr(path=\"%s\", name=\"%s\", value=\"%s\", size=%d, flags=0x%08x)\n",
	    path, name, value, size, flags);
    bb_fullpath(fpath, path);

    return log_syscall("lsetxattr", lsetxattr(fpath, name, value, size, flags), 0);
}

/** Get extended attributes */
int bb_getxattr(const char *path, const char *name, char *value, size_t size)
{
    int retstat = 0;
    char fpath[PATH_MAX];
    
    log_msg("\nbb_getxattr(path = \"%s\", name = \"%s\", value = 0x%08x, size = %d)\n",
	    path, name, value, size);
    bb_fullpath(fpath, path);

    retstat = log_syscall("lgetxattr", lgetxattr(fpath, name, value, size), 0);
    if (retstat >= 0)
	log_msg("    value = \"%s\"\n", value);
    
    return retstat;
}

/** List extended attributes */
int bb_listxattr(const char *path, char *list, size_t size)
{
    int retstat = 0;
    char fpath[PATH_MAX];
    char *ptr;
    
    log_msg("\nbb_listxattr(path=\"%s\", list=0x%08x, size=%d)\n",
	    path, list, size
	    );
    bb_fullpath(fpath, path);

    retstat = log_syscall("llistxattr", llistxattr(fpath, list, size), 0);
    if (retstat >= 0) {
	log_msg("    returned attributes (length %d):\n", retstat);
	if (list != NULL)
	    for (ptr = list; ptr < list + retstat; ptr += strlen(ptr)+1)
		log_msg("    \"%s\"\n", ptr);
	else
	    log_msg("    (null)\n");
    }
    
    return retstat;
}

/** Remove extended attributes */
int bb_removexattr(const char *path, const char *name)
{
    char fpath[PATH_MAX];
    
    log_msg("\nbb_removexattr(path=\"%s\", name=\"%s\")\n",
	    path, name);
    bb_fullpath(fpath, path);

    return log_syscall("lremovexattr", lremovexattr(fpath, name), 0);
}
#endif

/** Open directory
 *
 * This method should check if the open operation is permitted for
 * this  directory
 *
 * Introduced in version 2.3
 */
int bb_opendir(const char *path, struct fuse_file_info *fi)
{
    DIR *dp;
    int retstat = 0;
    char fpath[PATH_MAX];
    
    log_msg("\nbb_opendir(path=\"%s\", fi=0x%08x)\n",
	  path, fi);
    bb_fullpath(fpath, path);

    // since opendir returns a pointer, takes some custom handling of
    // return status.
    dp = opendir(fpath);
    log_msg("    opendir returned 0x%p\n", dp);
    if (dp == NULL)
	retstat = log_error("bb_opendir opendir");
    
    fi->fh = (intptr_t) dp;
    
    log_fi(fi);
    
    return retstat;
}

/** Read directory
 *
 * This supersedes the old getdir() interface.  New applications
 * should use this.
 *
 * The filesystem may choose between two modes of operation:
 *
 * 1) The readdir implementation ignores the offset parameter, and
 * passes zero to the filler function's offset.  The filler
 * function will not return '1' (unless an error happens), so the
 * whole directory is read in a single readdir operation.  This
 * works just like the old getdir() method.
 *
 * 2) The readdir implementation keeps track of the offsets of the
 * directory entries.  It uses the offset parameter and always
 * passes non-zero offset to the filler function.  When the buffer
 * is full (or an error happens) the filler function will return
 * '1'.
 *
 * Introduced in version 2.3
 */

int bb_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset,
	       struct fuse_file_info *fi)
{
    int retstat = 0;
    DIR *dp;
    struct dirent *de;
    
    log_msg("\nbb_readdir(path=\"%s\", buf=0x%08x, filler=0x%08x, offset=%lld, fi=0x%08x)\n",
	    path, buf, filler, offset, fi);
    // once again, no need for fullpath -- but note that I need to cast fi->fh
    dp = (DIR *) (uintptr_t) fi->fh;

    // Every directory contains at least two entries: . and ..  If my
    // first call to the system readdir() returns NULL I've got an
    // error; near as I can tell, that's the only condition under
    // which I can get an error from readdir()
    de = readdir(dp);
    log_msg("    readdir returned 0x%p\n", de);
    if (de == 0) {
	retstat = log_error("bb_readdir readdir");
	return retstat;
    }

    // This will copy the entire directory into the buffer.  The loop exits
    // when either the system readdir() returns NULL, or filler()
    // returns something non-zero.  The first case just means I've
    // read the whole directory; the second means the buffer is full.
    do {
	log_msg("calling filler with name %s\n", de->d_name);
	if (filler(buf, de->d_name, NULL, 0) != 0) {
	    log_msg("    ERROR bb_readdir filler:  buffer full");
	    return -ENOMEM;
	}
    } while ((de = readdir(dp)) != NULL);
    
    log_fi(fi);
    
    return retstat;
}

/** Release directory
 *
 * Introduced in version 2.3
 */
int bb_releasedir(const char *path, struct fuse_file_info *fi)
{
    int retstat = 0;
    
    log_msg("\nbb_releasedir(path=\"%s\", fi=0x%08x)\n",
	    path, fi);
    log_fi(fi);

    // another trick
    if(strcmp(path, "/") != 0)
        closedir((DIR *) (uintptr_t) fi->fh);
    
    return retstat;
}

/** Synchronize directory contents
 *
 * If the datasync parameter is non-zero, then only the user data
 * should be flushed, not the meta data
 *
 * Introduced in version 2.3
 */
// when exactly is this called?  when a user calls fsync and it
// happens to be a directory? ??? >>> I need to implement this...
int bb_fsyncdir(const char *path, int datasync, struct fuse_file_info *fi)
{
    int retstat = 0;
    
    log_msg("\nbb_fsyncdir(path=\"%s\", datasync=%d, fi=0x%08x)\n",
	    path, datasync, fi);
    log_fi(fi);
    
    return retstat;
}

/**
 * Initialize filesystem
 *
 * The return value will passed in the private_data field of
 * fuse_context to all file operations and as a parameter to the
 * destroy() method.
 *
 * Introduced in version 2.3
 * Changed in version 2.6
 */
// Undocumented but extraordinarily useful fact:  the fuse_context is
// set up before this function is called, and
// fuse_get_context()->private_data returns the user_data passed to
// fuse_main().  Really seems like either it should be a third
// parameter coming in here, or else the fact should be documented
// (and this might as well return void, as it did in older versions of
// FUSE).
void *bb_init(struct fuse_conn_info *conn)
{
    log_msg("\nbb_init()\n");
    
    log_conn(conn);
    log_fuse_context(fuse_get_context());
    
    return BB_DATA;
}

/**
 * Clean up filesystem
 *
 * Called on filesystem exit.
 *
 * Introduced in version 2.3
 */
void bb_destroy(void *userdata)
{
    log_msg("\nbb_destroy(userdata=0x%08x)\n", userdata);
}

/**
 * Check file access permissions
 *
 * This will be called for the access() system call.  If the
 * 'default_permissions' mount option is given, this method is not
 * called.
 *
 * This method is not called under Linux kernel versions 2.4.x
 *
 * Introduced in version 2.5
 */
int bb_access(const char *path, int mask)
{
    log_msg("\nbb_access(path=\"%s\", mask=0%o)\n",path, mask);

#ifdef ORIGINAL
    int retstat = 0;
    char fpath[PATH_MAX];
   
    bb_fullpath(fpath, path);
    
    retstat = access(fpath, mask);
    
    if (retstat < 0)
	retstat = log_error("bb_access access");

    return retstat;
#else
    log_msg("BB_ACCESS RETURN 0!\n");
    return 0;  // another one
#endif
}

/**
 * Create and open a file
 *
 * If the file does not exist, first create it with the specified
 * mode, and then open it.
 *
 * If this method is not implemented or under Linux kernel
 * versions earlier than 2.6.15, the mknod() and open() methods
 * will be called instead.
 *
 * Introduced in version 2.5
 */
// Not implemented.  I had a version that used creat() to create and
// open the file, which it turned out opened the file write-only.

/**
 * Change the size of an open file
 *
 * This method is called instead of the truncate() method if the
 * truncation was invoked from an ftruncate() system call.
 *
 * If this method is not implemented or under Linux kernel
 * versions earlier than 2.6.15, the truncate() method will be
 * called instead.
 *
 * Introduced in version 2.5
 */
int bb_ftruncate(const char *path, off_t offset, struct fuse_file_info *fi)
{
    int retstat = 0;
    
    log_msg("\nbb_ftruncate(path=\"%s\", offset=%lld, fi=0x%08x)\n",
	    path, offset, fi);
    log_fi(fi);
    
    retstat = ftruncate(fi->fh, offset);
    if (retstat < 0)
	retstat = log_error("bb_ftruncate ftruncate");
    
    return retstat;
}

/**
 * Get attributes from an open file
 *
 * This method is called instead of the getattr() method if the
 * file information is available.
 *
 * Currently this is only called after the create() method if that
 * is implemented (see above).  Later it may be called for
 * invocations of fstat() too.
 *
 * Introduced in version 2.5
 */
int bb_fgetattr(const char *path, struct stat *statbuf, struct fuse_file_info *fi)
{
    int retstat = 0;
    
    log_msg("\nbb_fgetattr(path=\"%s\", statbuf=0x%08x, fi=0x%08x)\n",
	    path, statbuf, fi);
    log_fi(fi);

    // On FreeBSD, trying to do anything with the mountpoint ends up
    // opening it, and then using the FD for an fgetattr.  So in the
    // special case of a path of "/", I need to do a getattr on the
    // underlying root directory instead of doing the fgetattr().
    if (!strcmp(path, "/"))
	return bb_getattr(path, statbuf);
    
    retstat = fstat(fi->fh, statbuf);
    if (retstat < 0)
	retstat = log_error("bb_fgetattr fstat");
    
    log_stat(statbuf);
    
    return retstat;
}



/////////////////////////////////////////////////////////////////////////////////////////////////
//| OUR CODE |///////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////


// help functio to delete the first node of a list
void delete_first(list_of_blocks **head)
{
    list_of_blocks *current;

    current=*head;
    (*head)=(*head)->next;

    free(current);
}


//int (*fuse_fill_dir_t)(void *buf, const char *name, const struct stat *stbuf, off_t off);

// checks if we are in mount dir. If so the file names to be returned 
// will be taken from our array that reresents the files 
int my_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset,
	       struct fuse_file_info *fi)
{
    int retstat = 0;
    DIR *dp;
    struct dirent *de;
    // stupid attempt
    memset(buf, 0, sizeof(buf));
    
    if(strcmp(path, "/") == 0) // user asked for our directory
    {
        log_msg("MY_readdir(path=\"%s\",\n", path);
        for(int i=0; i<10; i++)
        {
            printf("time = %ld\n", files[i].time);

            if(files[i].time == 0) //invalid file
                continue;
            else
            {   
                log_msg("calling MY_filler with name %s\n", files[i].name);
                if (filler(buf, files[i].name, NULL, 0) != 0) 
                {
	                log_msg("    ERROR bb_readdir filler:  buffer full");
	                return -ENOMEM;
	            }
            }
        }
    }
    else //out of mount so bbfs will operate
    {

        log_msg("\nbb_readdir(path=\"%s\", buf=0x%08x, filler=0x%08x, offset=%lld, fi=0x%08x)\n",
	    path, buf, filler, offset, fi);
        // once again, no need for fullpath -- but note that I need to cast fi->fh


    
        dp = (DIR *) (uintptr_t) fi->fh;

        // Every directory contains at least two entries: . and ..  If my
        // first call to the system readdir() returns NULL I've got an
        // error; near as I can tell, that's the only condition under
        // which I can get an error from readdir()
        de = readdir(dp);
        log_msg("    readdir returned 0x%p\n", de);
        if (de == 0) 
        {
	        retstat = log_error("bb_readdir readdir");
	        return retstat;
        }

        // This will copy the entire directory into the buffer.  The loop exits
        // when either the system readdir() returns NULL, or filler()
        // returns something non-zero.  The first case just means I've
        // read the whole directory; the second means the buffer is full.
        do 
        {
	        log_msg("calling filler with name %s\n", de->d_name);
	        if (filler(buf, de->d_name, NULL, 0) != 0) 
            {
	            log_msg("    ERROR bb_readdir filler:  buffer full");
	            return -ENOMEM;
	        }
        } while ((de = readdir(dp)) != NULL);
    
        log_fi(fi);
    }
    
    return retstat;
}
// note that every path isrelative to "/"(mount) directory, so a path 
// will ether be "/" or "/file_name" !!!

//
int my_getattr(const char *path, struct stat *statbuf)
{
    for(int i=0; i<10; i++)
    {
        log_msg("[%d]: %s\n", i, files[i].name);
    }
    int retstat = 0;  //check if this is the right return value
    char fpath[PATH_MAX];

    if(strcmp(path, "/") != 0) //user asked for one of our files
    {
        log_msg("\nMY_getattr(path=\"%s\"",path);

        // constructing the file name
        strcpy(fpath, path);
        int j=0;
        while(j < PATH_MAX - 1)
        {
            fpath[j] = fpath[j + 1];
            j++;
        }
        log_msg(", file name: %s\n", fpath);

        for(int i=0; i<10; i++)
        {
            if(strcmp(fpath, files[i].name) == 0) //file found
            {
                retstat = lstat("/usr/include/stdio.h", statbuf); // we used that litle lstat trick
                statbuf->st_atime = files[i].time;                // to be sure that retstat and 
                statbuf->st_ctime = files[i].time;                // statbuff will have valid numbers
                statbuf->st_mtime = files[i].time;
                statbuf->st_size = files[i].size;
                log_stat(statbuf);
                return retstat;
            }
        }
        // file not found! Need to be created first!
        retstat = log_syscall("lstat", lstat("dummy", statbuf), 0);
        log_stat(statbuf);
        log_msg("retsat = %d\n", retstat);
        return retstat;   
    } 
    else
    {

        log_msg("\nbb_getattr(path=\"%s\", statbuf=0x%08x)\n",path, statbuf);
    
        bb_fullpath(fpath, path);

        retstat = log_syscall("lstat", lstat(fpath, statbuf), 0);
    
        log_stat(statbuf);
    
        return retstat;
    }
}


//
int my_open(const char *path, struct fuse_file_info *fi)
{
    int retstat = 0;
    int fd;
    char fpath[PATH_MAX];

    //if in mount dir then execute our open
    if(strcmp(path, "/") != 0) 
    {
        log_msg("\nMY_open(path=\"%s\"",path);

        // constructing the file name
        strcpy(fpath, path);
        int j=0;
        while(j < PATH_MAX - 1)
        {
            fpath[j] = fpath[j + 1];
            j++;
        }
        log_msg(", file_name: %s\n", fpath);

        for(int i=0; i<10; i++)
        {
            if(strcmp(fpath, files[i].name) == 0) //file found
            {
                fi->fh = i; // the position of the file in the array
                log_msg("retstat = %d\n", retstat);
                log_fi(fi);
                return retstat;
            }
        }
        // file not found 
        log_msg("retstat = %d, set by me\n", -1);
        return -1;
    }
    else //bbfs
    {    
        log_msg("\nbb_open(path\"%s\", fi=0x%08x)\n",path, fi);
        bb_fullpath(fpath, path);
    
        // if the open call succeeds, my retstat is the file descriptor,
        // else it's -errno.  I'm making sure that in that case the saved
        // file descriptor is exactly -1.
        fd = log_syscall("open", open(fpath, fi->flags), 0);
        if (fd < 0)
	        retstat = log_error("open");
	
        fi->fh = fd;

        log_fi(fi);
    
        return retstat;
    }
}


// function that cleans a whole directory.
// will be used to destroy the mount dir!
void Directory_Cleaner(const char *dirPath)
{
    DIR *dir = opendir(dirPath);
    if(dir == NULL) 
    {
        perror("Unable to open directory");
        return;
    }

    struct dirent *entry;
    while((entry = readdir(dir)) != NULL) 
    {
        //if(entry->d_type == DT_REG) // removed cause DT_REG not recognised
            char filePath[PATH_MAX];

            snprintf(filePath, PATH_MAX, "%s/%s", dirPath, entry->d_name);

            if(unlink(filePath) != 0)
                perror("Unable to delete file");

    }

    closedir(dir);
}



void my_destroy(void *userdata)
{
    char fpath[PATH_MAX];
    log_msg("MY_destroy\n");

    // list clear up
    for(int i=0; i<10; i++)
        while(files[i].head != NULL)
            delete_first(&files[i].head); 

    log_msg("Directory_Cleaner_To_Be_Called\n");
    bb_fullpath(fpath, "");
    Directory_Cleaner(fpath);
}

void *my_init(struct fuse_conn_info *conn)
{
    
    char fpath[PATH_MAX];
    log_msg("\nMY_init()\n");
    
    log_conn(conn);
    log_fuse_context(fuse_get_context());

    for(int i=0; i<10; i++)
    {
        files[i].size = 0;
        files[i].time = 0;
        files[i].head = NULL;
        strcpy(files[i].name, "\0\0\0\0\0\0\0\0\0\0");
    }
    
    for(int j=0; j<160; j++)
    {
        block_array[j].hash_code = -1;
        block_array[j].ptr_to_block = NULL;
        strcpy(block_array[j].name, "\0\0\0\0\0\0\0\0\0\0");

    }
    
    // clean up the mount directory if not empty
    log_msg("Directory_Cleaner_To_Be_Called\n");
    bb_fullpath(fpath, "");
    Directory_Cleaner(fpath);
    
    return BB_DATA;
}


/** Remove a file */
int my_unlink(const char *path)
{
    //debug print
    for(int i=0; i<10; i++)
    {
        log_msg("\nname: %s\nhead: %p", files[i].name, files[i].head);
    }
    char fpath[PATH_MAX];
    list_of_blocks *nxt;
    list_of_blocks *nxt2;
    int delete = 1;
    int retstat = 0;
    char block_path[PATH_MAX];

    if(strcmp(path, "/") != 0)
    {
        log_msg("MY_unlink(path=\"%s\")\n",path);

        // constructing the file name
        strcpy(fpath, path);
        int j=0;
        while(j < PATH_MAX - 1)
        {
            fpath[j] = fpath[j + 1];
            j++;
        }
        log_msg(", file_name: %s\n", fpath);

        for(int i=0; i<10; i++)
        {
            if(strcmp(fpath, files[i].name) == 0) //file found
            {
                log_msg("File found\n");
                nxt = files[i].head;
                while(nxt != NULL)
                {
                    delete = 1;

                    // we search to find if the block
                    // belongs to another file
                    for(int k=0; k<10; k++)
                    {
                        if(k == i)  //dont check the same file
                            continue;
                        else if(files[k].time == 0) //probably a deleted file
                            continue;
                        else
                        {
                            nxt2 = files[k].head;
                            while(nxt2 != NULL)
                            {
                                if(nxt2->ptr_to_block->hash_code == nxt->ptr_to_block->hash_code) //found
                                {
                                    delete = 0;
                                    break;
                                }
                            
                                nxt2 = nxt2->next;
                            }
                        }
                        if(!delete) // block wont be deleted! Check the next block
                            break;
                    }
                    if(delete) // block to be deleted
                    {
                        // block array management
                        for(int l=0; l<size_barray; l++) 
                        {
                            if(strcmp(nxt->ptr_to_block->name, "") == 0)
                                break;
                            // Delete Block From Root
                            // unlink should delete since
                            // the file is only linked with 1 real dir
                            bb_fullpath(block_path, nxt->ptr_to_block->name);
                            log_msg("Right Before The delete in storage\nfile_name: %s\nblock_path: %s", nxt->ptr_to_block->name, block_path);
                            retstat = unlink(block_path);
                            if(retstat)
                                perror("Unable to delete file");

                            // Block Array Management 
                            if(nxt->ptr_to_block->hash_code == block_array[l].hash_code) //found
                            {
                                for(int m=l; m<size_barray; m++) // keep the array tied up
                                {
                                    if(m == 159) //in case 
                                    {
                                        block_array[m].hash_code = -1;
                                        block_array[m].ptr_to_block = NULL;
                                        strcpy(block_array[m].name, "\0\0\0\0\0\0\0\0\0\0");
                                    }
                                    else
                                        block_array[m] = block_array[m+1];
                                        
                                }
                            }
                        }
                    //did delete!
                    size_barray--;
                    }
                    nxt = nxt->next;
                }
                // list free
                while(files[i].head != NULL)
                    delete_first(&files[i].head);

                // init values to the meata data 
                files[i].size = 0;
                files[i].time = 0;
                files[i].head = NULL;
                strcpy(files[i].name, "\0\0\0\0\0\0\0\0\0\0");

                return retstat;
            }
        }
    }
    else //bbfs
    {    
        log_msg("bb_unlink(path=\"%s\")\n",path);
        bb_fullpath(fpath, path);

        return log_syscall("unlink", unlink(fpath), 0);
    }
}


int my_mknod(const char *path, mode_t mode, dev_t dev)
{
    int retstat = 0;
    char fpath[PATH_MAX];
    
    if(strcmp(path, "/") != 0) //file in our directory
    {

        log_msg("\nMY_mknod(path=\"%s\", mode=0%3o, dev=%lld)\n",path, mode, dev);
        bb_fullpath(fpath, path);

        for(int i=0; i<10; i++)
        {
            if(files[i].time == 0)
            {
                // constructing the file name
                strcpy(fpath, path);
                int j=0;
                while(j < PATH_MAX - 1)
                {
                    fpath[j] = fpath[j + 1];
                    j++;
                }
                log_msg(", file_name: %s\n", fpath);

                //create file
                strcpy(files[i].name, fpath);
                files[i].time = time(NULL);
                files[i].head = NULL;
                log_msg("retstat = %d\n", retstat);
                return retstat;
            }
        }   
        //return retstat;    
        log_msg("retstat = %d , set by me!\n", -1);  
        return -1; 
    }
    else
    {

        log_msg("\nbb_mknod(path=\"%s\", mode=0%3o, dev=%lld)\n",
	    path, mode, dev);
        bb_fullpath(fpath, path);
    
        // On Linux this could just be 'mknod(path, mode, dev)' but this
        // tries to be be more portable by honoring the quote in the Linux
        // mknod man page stating the only portable use of mknod() is to
        // make a fifo, but saying it should never actually be used for
        // that.
        if (S_ISREG(mode)) 
        {
	        retstat = log_syscall("open", open(fpath, O_CREAT | O_EXCL | O_WRONLY, mode), 0);
	    if (retstat >= 0)
	        retstat = log_syscall("close", close(retstat), 0);
        } else
	    if (S_ISFIFO(mode))
	        retstat = log_syscall("mkfifo", mkfifo(fpath, mode), 0);
	    else
	        retstat = log_syscall("mknod", mknod(fpath, mode, dev), 0);

    
        return retstat;
    }
}


// maybe not needed. It might create more problems than it solves
int my_utime(const char *path, struct utimbuf *ubuf)
{
    char fpath[PATH_MAX];

    if(strcmp(path, "/") != 0)
    {
        log_msg("\nMY_utime(path=\"%s\", ubuf=0x%08x)\n",path, ubuf);
        for(int i=0; i<10; i++)
        {
            if(strcmp(fpath, files[i].name) == 0) //file found
            {
                // on the virtual file the time is already updated
                // this is another little hack
                // it might be a little bit fucked up 
                //return log_syscall("utime", utime("/usr/include/stdio.h", ubuf), 0);
                return 666666;
            }
        }
    }
    else
    {
        log_msg("\nbb_utime(path=\"%s\", ubuf=0x%08x)\n",path, ubuf);
        bb_fullpath(fpath, path);

        return log_syscall("utime", utime(fpath, ubuf), 0);
    }
}

// read with the right args
int my_read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi)
{
    int retstat = 0;
    char fpath[PATH_MAX];
    int times_to_read = size / 4096;
    offset = offset / 4096;
    list_of_blocks *nxt;
    int sum = 0;
    char path_to_block[PATH_MAX];
    FILE *fp;


    if(strcmp(path, "/") != 0)
    {
        log_msg("\nMY_read(path=\"%s\", buf=0x%08x, size=%d, offset=%lld, fi=0x%08x)\n",
	    path, buf, size, offset, fi);

        // constructing the file name
        strcpy(fpath, path);
        int j=0;
        while(j < PATH_MAX - 1)
        {
            fpath[j] = fpath[j + 1];
            j++;
        }
        log_msg(", file_name: %s\n", fpath);

        for(int i=0; i<10; i++)
        {
            if(strcmp(fpath, files[i].name) == 0) //file found
            {
                int j = 0;
                log_msg("11111111\n");

                nxt =  files[i].head;
                log_msg("\nhere here24%p \n", files[2].head);

                
                while(j < offset) //offset fix, how many blocks after the start we gonna read
                {
                    nxt = nxt->next;
                    j++;
                    log_msg("111111121\n");

                }

                j = 0;
                if(nxt == NULL)
                    log_msg("nxt = NULL\ni = %d\n", i);
                while(nxt != NULL)
                {
                    bb_fullpath(path_to_block,nxt->ptr_to_block->name );
                    log_msg("name = %s \npath_to_b = %s\ncurr =%p next = %p", nxt->ptr_to_block->name, path_to_block, nxt, nxt->next);
                    fp = fopen(path_to_block, "r");
                    retstat = fread(&buf[j*4096], 1, 4096, fp);
                    if(retstat != 4096)
                        perror("fread");
                    nxt = nxt->next;
                    sum += retstat;
                    j++;
                    log_msg("\n%s\n j = %d\n retstat = %d\n sum = %d", buf, j, retstat, sum);

                    
                }
                // i supose this will work just fine filling the buff 
                return sum;
                // this shit might cause a problem...

            }
        }


    }  
    else
    {  
        log_msg("\nbb_read(path=\"%s\", buf=0x%08x, size=%d, offset=%lld, fi=0x%08x)\n",
	    path, buf, size, offset, fi);
        // no need to get fpath on this one, since I work from fi->fh not the path
        log_fi(fi);

        return log_syscall("pread", pread(fi->fh, buf, size, offset), 0);
    }
}



///////////////////////////////////////////////////////////////
//| GIANNIS |/////////////////////////////////////////////////
//////////////////////////////////////////////////////////////



long long compute_hash(const char s[]) {
  const int p = 31;
  const int m = 1e9 + 9;
  long long hash_value = 0;
  long long p_pow = 1;
  for (int i = 0; i < M; i++) {
    hash_value = (hash_value + (s[i] - 'a' + 1) * p_pow) % m;
    p_pow = (p_pow * p) % m;
  }
  return hash_value;
}

void list_appent(list_of_blocks **curr) {
  list_of_blocks *temp = malloc(sizeof(list_of_blocks));

  if (temp == NULL) {
    EXIT_FAILURE;
  }
  (*curr)->next = temp;
  *curr = (*curr)->next;
  (*curr)->next = NULL;
}

void list_first_append(list_of_blocks **curr, int k ) {
  list_of_blocks *temp = malloc(sizeof(list_of_blocks));
  if (temp == NULL) {
    EXIT_FAILURE;
  }
  files[k].head = temp;
  *curr = temp;
  (*curr)->next = NULL;
log_msg("\nhere here2 %p \n", files[k].head);

}

int freeFileSpot(void){
  for(int i =0; i < 10; i++){
    if(files[i].size == 0){
      return i;
    }
  }
  return -1;
}


void StorageManager(const char *buf, size_t size, int pos, const char *path, off_t offset) 
{
  int check, i = 0, j = 0, hashCode, x = 0;
    log_msg("\nStoragenanage,pos is [%d], size [%d]\n", pos, size);

  list_of_blocks *curr = NULL;
  int k = pos;
  char cpBuf[M + 1];
  char extention;
  char flag = '0';
   int times_to_write = 0; /* since the size_t size is integer multiple of 4096
                             bytes (or 4KB) i will count how many times has the
                             fwrite have to get called */

  times_to_write = size / M;
    log_msg("\nStoragenanage, !!!! times is [%d]\n", times_to_write);

  while (times_to_write > 0) {
    //printf("\ntimeS: %d\n", times_to_write);
    log_msg("\nStoragenanage, !!!! times is [%d]\n", times_to_write);

    if(offset != 0){
        curr = files[k].head;
        while(curr->next != NULL){
            curr = curr->next;
        }
    }
    
    // coping into a buffer
  for (i = 0; i < M; i++, j++) {
    cpBuf[i] = buf[j];
  }
    log_msg("\nStoragenanage, !!!! times is [%d,i:%d,j:%d] cur %p\n", times_to_write,i,j, curr);

  hashCode = compute_hash(cpBuf);
  //printf("\nj=%d cpbuf->> %c ##, $$%d\n", j, cpBuf[3], hashCode);
    log_msg("\ncheck %d ,pos %d ,times to write %d hashcoed %d\n", check, pos,times_to_write ,hashCode);


  for (i = 0; i < 160; i++) {
    if (block_array[i].hash_code == hashCode) {
    log_msg("\nCOMMON BLOCK\n");

      flag = '1';
      times_to_write--;
      if (NULL == curr) {
        list_first_append(&curr, k);

        curr->ptr_to_block = &block_array[i];
        
      } else {
        list_appent(&curr);

        curr->ptr_to_block = &block_array[i];
      }
      break;
    }
  }

  if (flag == '1') {
    files[k].size += M;
    flag = '0';
    continue;
  }


  FILE *newBlock;
  char fpath[PATH_MAX];
  bb_fullpath(fpath, path);


  char newName[60] = {'\0'};
  char realName[16] = "/Block\0\0\0\0\0";
    log_msg("\nbsize = %d \n", size_barray);
  if(size_barray > 24){
    extention = x + 'a';
    x++;
  }
  else{
    extention = size_barray + 'A';
  }
  //newName[16] = extention;
  realName[5] = extention;
  bb_fullpath(newName, realName);

  newBlock = fopen(newName, "w+");
  
  check = fwrite(cpBuf, 1, M, newBlock);

  if (check < 0) {
    perror("");
  }
  block_array[size_barray].hash_code = hashCode;
  block_array[size_barray].ptr_to_block = newBlock;
  strcpy(block_array[size_barray].name, realName);
  //printf("\nWrite::name is: %s", block_array[size_barray].name);

    
    log_msg("\nhere here 3%s \n", files[pos].name);

  if (NULL == curr) {

    list_first_append(&curr, k);
    log_msg("\nhere here2 %p \n", files[pos].head);


    curr->ptr_to_block = &block_array[size_barray];
  } else {
    list_appent(&curr);

    curr->ptr_to_block = &block_array[size_barray];
  }
      
    size_barray++;
    files[k].size += M;
    times_to_write--;

    //printf("\nthe size f the file is : %ld", files[k].size);

  }
}

int my_write(const char *path, const char *buf, size_t size, off_t offset,struct fuse_file_info *fi) 
{
    int i;
    int retstat = 0;
    char fpath[PATH_MAX];
    log_msg("111MY_write,size = %d,buf = %c", size, buf[3]);

    if(strcmp(path, "/") != 0) //file in our directory
    {
        // constructing the file name
        strcpy(fpath, path);
        int j=0;
        while(j < PATH_MAX - 1)
        {
            fpath[j] = fpath[j + 1];
            j++;
        }
        //for an existent file
        for(i=0; i<10; i++)
            if(strcmp(fpath, files[i].name) == 0)
                break;


        StorageManager(buf, size, i, path, offset);

        //log_fi(fi);
        return size; 
    }
    else //bbfs
    {
        log_msg("\nbb_write(path=\"%s\", buf=0x%08x, size=%d, offset=%lld, fi=0x%08x)\n",
	    path, buf, size, offset, fi);
        // no need to get fpath on this one, since I work from fi->fh not the path
        log_fi(fi);

        return log_syscall("pwrite", pwrite(fi->fh, buf, size, offset), 0);

    }
}











#ifdef ORIGINAL
struct fuse_operations bb_oper = 
{
  .getattr = bb_getattr,
  .readlink = bb_readlink,
  // no .getdir -- that's deprecated
  .getdir = NULL,
  .mknod = bb_mknod,
  .mkdir = bb_mkdir,
  .unlink = bb_unlink,
  .rmdir = bb_rmdir,
  .symlink = bb_symlink,
  .rename = bb_rename,
  .link = bb_link,
  .chmod = bb_chmod,
  .chown = bb_chown,
  .truncate = bb_truncate,
  .utime = bb_utime,
  .open = bb_open,
  .read = bb_read,
  .write = bb_write,
  /** Just a placeholder, don't set */ // huh???
  .statfs = bb_statfs,
  .flush = bb_flush,
  .release = bb_release,
  .fsync = bb_fsync,
  
#ifdef HAVE_SYS_XATTR_H
  .setxattr = bb_setxattr,
  .getxattr = bb_getxattr,
  .listxattr = bb_listxattr,
  .removexattr = bb_removexattr,
#endif
  
  .opendir = bb_opendir,
  .readdir = bb_readdir,
  .releasedir = bb_releasedir,
  .fsyncdir = bb_fsyncdir,
  .init = bb_init,
  .destroy = bb_destroy,
  .access = bb_access,
  .ftruncate = bb_ftruncate,
  .fgetattr = bb_fgetattr
};

#else
struct fuse_operations bb_oper = 
{
  .getattr = my_getattr,              //
  .readlink = bb_readlink,
  // no .getdir -- that's deprecated
  .getdir = NULL,
  .mknod = my_mknod,                //
  .mkdir = bb_mkdir,
  .unlink = my_unlink,             //
  .rmdir = bb_rmdir,
  .symlink = bb_symlink,
  .rename = bb_rename,
  .link = bb_link,
  .chmod = bb_chmod,
  .chown = bb_chown,
  .truncate = bb_truncate,
  .utime = bb_utime,                    //
  .open = my_open,                      //
  .read = my_read,                      //
  .write = my_write,                    //
  /** Just a placeholder, don't set */ // huh???
  .statfs = bb_statfs,
  .flush = bb_flush,
  .release = bb_release,
  .fsync = bb_fsync,
  
#ifdef HAVE_SYS_XATTR_H
  .setxattr = bb_setxattr,
  .getxattr = bb_getxattr,
  .listxattr = bb_listxattr,
  .removexattr = bb_removexattr,
#endif
  
  .opendir = bb_opendir,
  .readdir = my_readdir,          //
  .releasedir = bb_releasedir,
  .fsyncdir = bb_fsyncdir,
  .init = my_init,                //
  .destroy = my_destroy,          //
  .access = bb_access,
  .ftruncate = bb_ftruncate,
  .fgetattr = bb_fgetattr
};

#endif

void bb_usage()
{
    fprintf(stderr, "usage:  bbfs [FUSE and mount options] rootDir mountPoint\n");
    abort();
}

int main(int argc, char *argv[])
{
    int fuse_stat;
    struct bb_state *bb_data;



    // bbfs doesn't do any access checking on its own (the comment
    // blocks in fuse.h mention some of the functions that need
    // accesses checked -- but note there are other functions, like
    // chown(), that also need checking!).  Since running bbfs as root
    // will therefore open Metrodome-sized holes in the system
    // security, we'll check if root is trying to mount the filesystem
    // and refuse if it is.  The somewhat smaller hole of an ordinary
    // user doing it with the allow_other flag is still there because
    // I don't want to parse the options string.
    if ((getuid() == 0) || (geteuid() == 0)) 
    {
    	fprintf(stderr, "Running BBFS as root opens unnacceptable security holes\n");
    	return 1;
    }

    printf("User ID: %d\n", getuid());


    // See which version of fuse we're running
    fprintf(stderr, "Fuse library version %d.%d\n", FUSE_MAJOR_VERSION, FUSE_MINOR_VERSION);
    
    // Perform some sanity checking on the command line:  make sure
    // there are enough arguments, and that neither of the last two
    // start with a hyphen (this will break if you actually have a
    // rootpoint or mountpoint whose name starts with a hyphen, but so
    // will a zillion other programs)
    if ((argc < 3) || (argv[argc-2][0] == '-') || (argv[argc-1][0] == '-'))
	bb_usage();

    bb_data = malloc(sizeof(struct bb_state));
    if (bb_data == NULL) {
	perror("main calloc");
	abort();
    }

    // Pull the rootdir out of the argument list and save it in my
    // internal data
    bb_data->rootdir = realpath(argv[argc-2], NULL);
    argv[argc-2] = argv[argc-1];
    argv[argc-1] = NULL;
    argc--;
    
    bb_data->logfile = log_open();
    
    // turn over control to fuse
    fprintf(stderr, "about to call fuse_main\n");
    fuse_stat = fuse_main(argc, argv, &bb_oper, bb_data);
    fprintf(stderr, "fuse_main returned %d\n", fuse_stat);
    
    return fuse_stat;
}
