# Dynamic Memory Allocator

A custom implementation of a dynamic memory allocator (malloc, free, realloc) in C.

## Build and Run

### Prerequisites
- GCC (with 32-bit support)
- Make

**Note for 64-bit Users:**
This project requires 32-bit libraries. If you are on a 64-bit system (e.g Ubuntu 24.04), install `gcc-multilib`:
```bash
sudo apt install gcc-multilib
```

### Compilation
To build the driver (`mdriver`):
```bash
make
```

## Project Structure

- `mm.c`: Core allocator implementation.
- `mm.h`: Allocator header.
- `Makefile`: Build configuration.

## Design Overview (Achieves 92.7/100 on provided benchmark)

- **Explicit Free List**: The allocator uses an explicit free list with a doubly linked list of free blocks. I initially implemented an implicit free list, but it proved too slow. The explicit design allows O(1) removal of blocks from the free list during allocation.

- **Segregated Lists**: Then I used segregated lists to further optimize the performance. Free blocks are categorized into size classes (e.g: 1–2 words, 4–8 words, 2^k..), with each class maintaining its own free list. This significantly reduces search time by limiting traversal to blocks of relevant sizes.

- **Heap Prologue Storage**: One non-trivial design challenge was deciding where to store the size-class head pointers. I utilized unused space in the heap prologue to store the list heads for each class, keeping metadata within the heap and avoiding external data structures.

## Credits
The files I used for benchmarking were provided by the CS:APP. The core allocator implementation (`mm.c`) is my own work.