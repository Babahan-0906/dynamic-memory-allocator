/*
 * mm-naive.c - The fastest, least memory-efficient malloc package.
 * 
 */
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include <string.h>

#include "mm.h"
#include "memlib.h"

/* single word (4) or double word (8) alignment */
#define ALIGNMENT 8

/* rounds up to the nearest multiple of ALIGNMENT */
#define ALIGN(size) (((size) + (ALIGNMENT-1)) & ~0x7)


#define SIZE_T_SIZE (ALIGN(sizeof(size_t)))
#define WSIZE 4
#define DSIZE 8
#define CHUNKSIZE (1<<12)

#define MAX(x, y) ((x) > (y) ? (x) : (y))

#define PACK(size, alloc) ((size) | (alloc))

#define GET(p) (*(unsigned int *)(p))
#define PUT(p, val) (*(unsigned int *)(p) = (val))

#define GET_PTR(p) (*(void **)(p))
#define PUT_PTR(p, val) (*(void **)(p) = (val))

#define GET_SIZE(p) (GET(p) & ~0x7)
#define GET_ALLOC(p)(GET(p) & 0x1)

#define HDRP(bp) ((char *)(bp) - WSIZE)
#define FTRP(bp) ((char *)(bp) + GET_SIZE(HDRP(bp)) - DSIZE)

#define NEXT_BLKP(bp) ((char *)(bp) + GET_SIZE(((char *)(bp) - WSIZE)))
#define PREV_BLKP(bp) ((char *)(bp) - GET_SIZE(((char *)(bp) - DSIZE)))

#define PREV_PTR_LOC(bp)  ((char *)(bp))
#define NEXT_PTR_LOC(bp)  ((char *)(bp) + WSIZE)

#define CLASS_SIZE 20

// static void *free_list[CLASS_SIZE];
static char *heap_head;
#define FREE_LIST_PTR(i) ((char *)(heap_head) + (i * WSIZE))
#define GET_FREE_LIST(i) (*(void **)(FREE_LIST_PTR(i)))
#define SET_FREE_LIST(i, ptr) (*(void **)(FREE_LIST_PTR(i)) = (ptr))

int mm_check();

/* class selection function */
int get_free_block_class(size_t size)
{
    // dry run: 5 / 2 -> 2 / 2 -> 1 / 2 -> 0 => 3, 2^3 = 8;
    int count = 0;
    while (size > 0  &&  count < CLASS_SIZE - 1)
    {
        count ++;
        size /= 2;
    }
    return count;
}

void store_free_block(void *bp)
{
    size_t size = GET_SIZE(HDRP(bp));
    int free_block_class_index = get_free_block_class(size);

    PUT_PTR(NEXT_PTR_LOC(bp), GET_FREE_LIST(free_block_class_index));
    PUT_PTR(PREV_PTR_LOC(bp), NULL);
    if (GET_FREE_LIST(free_block_class_index) != NULL)
        PUT_PTR(PREV_PTR_LOC(GET_FREE_LIST(free_block_class_index)), bp);
    SET_FREE_LIST(free_block_class_index, bp);

    // printf("mm_check at store_free_block: %d\n", mm_check());
}

void delete_node(void *bp)
{
    size_t size = GET_SIZE(HDRP(bp));
    int free_block_class_index = get_free_block_class(size);

    // void *current_block = bp;
    void *prev_block = GET_PTR(PREV_PTR_LOC(bp));
    void *next_block = GET_PTR(NEXT_PTR_LOC(bp));

    if (prev_block == NULL)
        SET_FREE_LIST(free_block_class_index, next_block);
    if (prev_block != NULL)
        PUT_PTR(NEXT_PTR_LOC(prev_block), next_block);
    if (next_block != NULL)
        PUT_PTR(PREV_PTR_LOC(next_block), prev_block);

    // printf("mm_check at delete_node: %d\n", mm_check());
}

static void *coalesce(void *bp)
{
    // so this function should recieve a pointer, which is currently freed block
    // check if one block behind is allocated or not, check the block after footer of bp whether its allocated or not
    // if allocated merge
    size_t prev_alloc = (bp == heap_head) ? 1 : GET_ALLOC(FTRP(PREV_BLKP(bp)));
    size_t next_alloc = GET_ALLOC(HDRP(NEXT_BLKP(bp)));
    size_t size = GET_SIZE(HDRP(bp));

    if (next_alloc  &&  prev_alloc)
    {
        store_free_block(bp);
        // printf("mm_check at coalesce: %d\n", mm_check());
        return bp;
    }
    
    if (!prev_alloc  &&  next_alloc)
    {
        delete_node(PREV_BLKP(bp));

        size += GET_SIZE(HDRP(PREV_BLKP(bp)));
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
        PUT(FTRP(bp), PACK(size, 0));
        bp = PREV_BLKP(bp);

        store_free_block(bp);
    }
    else if (!next_alloc  &&  prev_alloc)
    {
        delete_node(PREV_BLKP(bp));

        size += GET_SIZE(HDRP(NEXT_BLKP(bp)));
        PUT(HDRP(bp), PACK(size, 0));
        PUT(FTRP(bp), PACK(size, 0));
        
        store_free_block(bp);
    }
    else
    {
        delete_node(PREV_BLKP(bp));


        size += GET_SIZE(HDRP(NEXT_BLKP(bp))) + GET_SIZE(HDRP(PREV_BLKP(bp)));
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
        PUT(FTRP(NEXT_BLKP(bp)), PACK(size, 0));
        bp = PREV_BLKP(bp);

        store_free_block(bp);
    }

    // printf("mm_check at coalesce: %d\n", mm_check());
    return bp;
}

static void *extend_heap(size_t words)
{
    char *bp;
    size_t size;
    size = (words % 2) ? (words+1) * WSIZE : words * WSIZE;
    if ((long)(bp = mem_sbrk(size)) == -1)
        return NULL;

    PUT(HDRP(bp), PACK(size, 0));
    PUT(FTRP(bp), PACK(size, 0));
    PUT(HDRP(NEXT_BLKP(bp)), PACK(0, 1));

    bp = coalesce(bp);

    // printf("mm_check at extend_heap: %d\n", mm_check());
    return bp;
}

int mm_init(void)
{
    // storing classes 
    int init_size = (CLASS_SIZE + 4) * WSIZE;
    char *prologue_ptr;

    void *first_empty_block;
    if ((heap_head = mem_sbrk(init_size)) == (void *)-1)
        return -1;
    for (int i = 0; i<CLASS_SIZE; i++) {
        SET_FREE_LIST(i, NULL);
    }

    prologue_ptr = heap_head + (CLASS_SIZE * WSIZE); // skip free block class region
    PUT(prologue_ptr, 0);
    PUT(prologue_ptr + (1*WSIZE), PACK(DSIZE, 1));
    PUT(prologue_ptr + (2*WSIZE), PACK(DSIZE, 1));
    PUT(prologue_ptr + (3*WSIZE), PACK(0, 1));
    // heap_head += (2*WSIZE);
    
    if ((first_empty_block = extend_heap(CHUNKSIZE/WSIZE)) == NULL)
        return -1;

    // printf("mm_check at mm_init: %d\n", mm_check());
    return 0;
}

void place(void *bp, size_t asize)
{
    size_t org_size = GET_SIZE(HDRP(bp));
    delete_node(bp);

    if ((org_size - asize) >= (2 * DSIZE))
    {
        PUT(HDRP(bp), PACK(asize, 1));
        PUT(FTRP(bp), PACK(asize, 1));
        
        void *remaining_free_block = NEXT_BLKP(bp);
        PUT(HDRP(remaining_free_block), PACK(org_size - asize, 0));
        PUT(FTRP(remaining_free_block), PACK(org_size - asize, 0));

        store_free_block(remaining_free_block);
    }
    else
    {
        PUT(HDRP(bp), PACK(org_size, 1));
        PUT(FTRP(bp), PACK(org_size, 1));
    }

    // printf("mm_check at place: %d\n", mm_check());
}

/* 
 * mm_malloc - Allocate a block by incrementing the brk pointer.
 *     Always allocate a block whose size is a multiple of the alignment.
 */
void *mm_malloc(size_t size)
{
    // printf("mm_check at mm_malloc: %d\n", mm_check());

    size_t asize;
    size_t extend_size;
    char *bp;
    int free_block_class_index;

    if (size == 0)
        return NULL;
    
    if (size <= DSIZE)
        asize = DSIZE * 2;
    else
        asize = DSIZE * ((size + DSIZE + DSIZE - 1) / DSIZE);

    free_block_class_index = get_free_block_class(asize);
    for (int i=free_block_class_index; i<CLASS_SIZE; i++)
    {
        bp = GET_FREE_LIST(i);
        while (bp != NULL)
        {
            if (GET_SIZE(HDRP(bp)) >= asize)
            {
                place(bp, asize);
                // printf("mm_check at mm_malloc: %d\n", mm_check());
                return bp;
            }
            bp = GET_PTR(NEXT_PTR_LOC(bp));
        }
    }

    extend_size = MAX(asize, CHUNKSIZE);
    if ((bp = extend_heap(extend_size / WSIZE)) == NULL)
        return NULL;

    place(bp, asize);

    // printf("mm_check at mm_malloc: %d\n", mm_check());
    return bp;
}

/*
 * mm_free - Freeing a block does nothing.
 */
void mm_free(void *ptr)
{
    // printf("mm_check at mm_free: %d\n", mm_check());

    size_t size = GET_SIZE(HDRP(ptr));
    PUT(HDRP(ptr), PACK(size, 0));
    PUT(FTRP(ptr), PACK(size, 0));
    coalesce(ptr);

    // printf("mm_check at mm_free: %d\n", mm_check());
}

/*
 * mm_realloc - Implemented simply in terms of mm_malloc and mm_free
 */
void *mm_realloc(void *ptr, size_t size)
{
    // printf("mm_check at mm_realloc: %d\n", mm_check());
    /*
        - check if neighbor is free
            yes -- stretch
            no -- reallocate to a completely new free block
    
    todo:
        need to try to shrink space without mimicing shrink

    */

    size_t asize;
    size_t old_size;
    void *newptr;
    
    if (ptr == NULL) return mm_malloc(size);
    if (size == 0) { mm_free(ptr); return NULL; }

    if (size <= DSIZE) asize = 2 * DSIZE;
    else asize = DSIZE * ((size + (DSIZE) + (DSIZE - 1)) / DSIZE);
    
    old_size = GET_SIZE(HDRP(ptr));
    if (old_size >= asize) {
        
        PUT(HDRP(ptr), PACK(asize, 1));
        PUT(FTRP(ptr), PACK(asize, 1));

        void *remaining_free_block = NEXT_BLKP(ptr);
        PUT(HDRP(remaining_free_block), PACK(old_size - asize, 0));
        PUT(FTRP(remaining_free_block), PACK(old_size - asize, 0));

        coalesce(remaining_free_block);

        return ptr;
    }

    void *next_bp = NEXT_BLKP(ptr);
    size_t next_size = GET_SIZE(HDRP(next_bp));

    if (!GET_ALLOC(HDRP(next_bp))  &&  ((old_size + next_size)) >= asize) // stretch
    {
        delete_node(next_bp);

        PUT(HDRP(ptr), PACK(old_size + next_size, 1));
        PUT(FTRP(ptr), PACK(old_size + next_size, 1));

        return ptr;
    }

    newptr = mm_malloc(size);
    if (newptr == NULL)
      return NULL;
      
    memcpy(newptr, ptr, old_size - DSIZE);
    mm_free(ptr);

    return newptr;
}

int mm_check()
{
    /*
    * - check prologoue & epilogue 
    - check header footer of each block 
    - check for coalescednes, i.e if two free block combined 
    - if free blocks marked free (prev/next ptrs, 0 bit) - */
    void *bp;

    if (GET_SIZE(HDRP(heap_head)) != DSIZE || !GET_ALLOC(HDRP(heap_head))) {
        // printf("(error) prologue header not correct\n");
        return 0;
    }

    if (GET_SIZE(FTRP(heap_head)) != DSIZE || !GET_ALLOC(FTRP(heap_head))) {
        // printf("(error) prologue footer incorrect\n");
        return 0;
    }

    bp = NEXT_BLKP(heap_head);
    while (GET_SIZE(HDRP(bp)) > 0)
        bp = NEXT_BLKP(bp);

    if (GET_SIZE(HDRP(bp)) != 0 || !GET_ALLOC(HDRP(bp))) {
        // printf("(error) epilogoue incorrect\n");
        return 0;
    }

    return 1;
}
