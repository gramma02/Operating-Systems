# SLOB Best-Fit Allocator

Operating Systems (ECE318), University of Thessaly, 2023.

Changes to the Linux kernel (5.4.86) SLOB memory allocator so that it uses Best-Fit instead of First-Fit, both when choosing a page and when choosing a block inside it, to reduce external fragmentation. Two new system calls report total allocated and total free memory.

- `slob.c`: modified allocator (original code kept under `#ifdef ORIGINAL`)
- `patch_3`: full kernel patch, including the system calls
- `stats.c`, `mem_free.c`, `memory_eater.c`: user-space test programs
- `*_stats`, `*_results`: measurements for Best-Fit and First-Fit

Authors: Petros Grammatikou, Giannis
