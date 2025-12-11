/*
 * mm-naive.c - The fastest, least memory-efficient malloc package.
 * 
 * In this naive approach, a block is allocated by simply incrementing
 * the brk pointer.  A block is pure payload. There are no headers or
 * footers.  Blocks are never coalesced or reused. Realloc is
 * implemented directly using mm_malloc and mm_free.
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
#define CHUNKSIZE (1<<12) // extend heap by 2^12 bytes

#define MAX(x, y) ((x) > (y) ? (x) : (y))

#define PACK(size, alloc) ((size) | (alloc)) // create a header/footer word

#define GET(p) (*(unsigned int *)(p))
#define PUT(p, val) (*(unsigned int *)(p) = (val))

#define GET_PTR(p) (*(void **)(p))
#define PUT_PTR(p, val) (*(void **)(p) = (val))

#define GET_SIZE(p) (GET(p) & ~0x7) // get size of block
#define GET_ALLOC(p)(GET(p) & 0x1) // check allocated bit or/not

#define HDRP(bp) ((char *)(bp) - WSIZE)
#define FTRP(bp) ((char *)(bp) + GET_SIZE(HDRP(bp)) - DSIZE) // here DSIZE acccounts  ()

#define NEXT_BLKP(bp) ((char *)(bp) + GET_SIZE(((char *)(bp) - WSIZE)))
#define PREV_BLKP(bp) ((char *)(bp) - GET_SIZE(((char *)(bp) - DSIZE)))

#define PREV_PTR_LOC(bp)  ((char *)(bp))
#define NEXT_PTR_LOC(bp)  ((char *)(bp) + DSIZE)
#define CLASS_SIZE 20
/*
index 2^0 - size 1
index 2^1 - size 2
index 2^2 - size 4
..
index 2^20 - size 2^20
*/
static void *free_list[CLASS_SIZE];
static char *heap_head;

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

    PUT_PTR(NEXT_PTR_LOC(bp), free_list[free_block_class_index]);
    PUT_PTR(PREV_PTR_LOC(bp), NULL);
    if (free_list[free_block_class_index] != NULL)
        PUT_PTR(PREV_PTR_LOC(free_list[free_block_class_index]), bp);
    free_list[free_block_class_index] = bp;
}

void delete_node(void *bp)
{
    size_t size = GET_SIZE(HDRP(bp));
    int free_block_class_index = get_free_block_class(size);

    // void *current_block = bp;
    void *prev_block = GET_PTR(PREV_PTR_LOC(bp));
    void *next_block = GET_PTR(NEXT_PTR_LOC(bp));

    if (prev_block == NULL)
        free_list[free_block_class_index] = next_block;
    if (prev_block != NULL)
        PUT_PTR(NEXT_PTR_LOC(prev_block), next_block);
    if (next_block != NULL)
        PUT_PTR(PREV_PTR_LOC(next_block), prev_block);
}

static void *coalesce(void *bp)
{
    // so this function should recieve a pointer, which is currently freed block
    // check if one block behind is allocated or not, check the block after footer of bp whether its allocated or not
    // if allocated merge
    size_t prev_alloc = GET_ALLOC(FTRP(PREV_BLKP(bp)));
    size_t next_alloc = GET_ALLOC(HDRP(NEXT_BLKP(bp)));
    size_t size = GET_SIZE(HDRP(bp));

    if (next_alloc  &&  prev_alloc) // nothing to coalesce
    {
        store_free_block(bp);
        return bp;
    }
    
    if (!prev_alloc  &&  next_alloc) // coalesce with prev block
    {
        delete_node(PREV_BLKP(bp));

        size += GET_SIZE(HDRP(PREV_BLKP(bp)));
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
        PUT(FTRP(bp), PACK(size, 0));
        bp = PREV_BLKP(bp);

        store_free_block(bp);
    }
    else if (!next_alloc  &&  prev_alloc) // coalesce with next block
    {
        delete_node(PREV_BLKP(bp));

        size += GET_SIZE(HDRP(NEXT_BLKP(bp)));
        PUT(HDRP(NEXT_BLKP(bp)), PACK(size, 0));
        PUT(HDRP(bp), PACK(size, 0));
        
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
    return coalesce(bp);
}

/* 
 * mm_init - initialize the malloc package.
 */
int mm_init(void)
{
    void *first_empty_block;
    if ((heap_head = mem_sbrk(4*WSIZE)) == (void *)-1)
        return -1;
    PUT(heap_head, 0);
    PUT(heap_head + (1*WSIZE), PACK(DSIZE, 1));
    PUT(heap_head + (2*WSIZE), PACK(DSIZE, 1));
    PUT(heap_head + (3*WSIZE), PACK(0, 1));
    heap_head += (2*WSIZE);
    
    if ((first_empty_block = extend_heap(CHUNKSIZE/WSIZE)) == NULL)
        return -1;
    return 0;
}

void place(void *bp, size_t asize)
{
    size_t org_size = GET_SIZE(HDRP(bp));
    delete_node(bp);

    if ((org_size - asize) >= (2 * DSIZE)) // if remainder big enough then try splitting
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
}

/* 
 * mm_malloc - Allocate a block by incrementing the brk pointer.
 *     Always allocate a block whose size is a multiple of the alignment.
 */
void *mm_malloc(size_t size)
{
    /*
    so here i should go through my heap header pointer, and check each blocks header ifts free and fits the size
    */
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
        bp = free_list[i];
        while (bp != NULL)
        {
            if (GET_SIZE(HDRP(bp)) >= asize)
            {
                place(bp, asize);
                return bp;
            }
            bp = GET_PTR(NEXT_PTR_LOC(bp));
        }
    }

    //----
    extend_size = MAX(asize, CHUNKSIZE);
    if ((bp = extend_heap(extend_size / WSIZE)) == NULL)
        return NULL;
    place(bp, asize);
    return bp;
}

/*
 * mm_free - Freeing a block does nothing.
 */
void mm_free(void *ptr)
{
    size_t size = GET_SIZE(HDRP(ptr));
    PUT(HDRP(ptr), PACK(size, 0));
    PUT(FTRP(ptr), PACK(size, 0));
    coalesce(ptr);
}

/*
 * mm_realloc - Implemented simply in terms of mm_malloc and mm_free
 */
void *mm_realloc(void *ptr, size_t size)
{
    void *oldptr = ptr;
    void *newptr;
    size_t copySize;
    
    newptr = mm_malloc(size);
    if (newptr == NULL)
      return NULL;
    copySize = *(size_t *)((char *)oldptr - SIZE_T_SIZE);
    if (size < copySize)
      copySize = size;
    memcpy(newptr, oldptr, copySize);
    mm_free(oldptr);
    return newptr;
}

int mm_check()
{
    /*
    - check prologoue & epilogue
    - check header footer of each block
    - check for coalescednes, i.e if two free block combined
    - if free blocks marked free (prev/next ptrs, 0 bit)
    - 
    */
    void *bp;

    if (GET_SIZE(HDRP(heap_head)) != DSIZE || !GET_ALLOC(HDRP(heap_head))) {
        printf("(error) prologue header not correct\n");
        return 0;
    }

    if (GET_SIZE(FTRP(heap_head)) != DSIZE || !GET_ALLOC(FTRP(heap_head))) {
        printf("(error) prologue footer incorrect\n");
        return 0;
    }

    bp = NEXT_BLKP(heap_head);
    while (GET_SIZE(HDRP(bp)) > 0)
        bp = NEXT_BLKP(bp);

    if (GET_SIZE(HDRP(bp)) != 0 || !GET_ALLOC(HDRP(bp))) {
        printf("(error) epilog incorrect\n");
        return 0;
    }

    return 1;
}
