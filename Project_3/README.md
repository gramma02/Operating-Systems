# Deduplicating File System (FUSE)

Operating Systems (ECE318), University of Thessaly, 2023.

A user-space file system built on FUSE, starting from the Big Brother File System (BBFS) tutorial. Files are split into 4KB blocks and each block is hashed. A block with the same contents as one already stored is not written again; the file just points to the existing block. A block is removed only when no file uses it anymore.

- `bbfs.c`: the file system (our code is marked `OUR CODE`)
- `log.c`, `log.h`, `params.h`, `config.h`: from the BBFS tutorial by Joseph J. Pfeiffer (GPLv3)

Build: `gcc -Wall bbfs.c log.c $(pkg-config fuse --cflags --libs) -o bbfs`
Run: `./bbfs rootdir mountdir`

Authors: Petros Grammatikou, Giannis
