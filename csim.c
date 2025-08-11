#include "cachelab.h"
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <getopt.h>
#include <string.h>
#include <math.h>

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1

struct set_line {
    int counter;
    int valid;
    unsigned long long tag;
    char *block;
};

struct cache_set {
    struct set_line *lines;
};

struct cache {
    struct cache_set *sets;
};

struct cache
warmup(long long sets, int lines, int block_size)
{
    struct cache cache_mem;
    struct cache_set set;
    struct set_line line;

    cache_mem.sets = (struct cache_set *)malloc(sizeof(struct cache_set) * sets);

    for (int i = 0; i < sets; i++) {
	set.lines = (struct set_line *)malloc(sizeof(struct set_line) * lines);
	cache_mem.sets[i] = set;

	for (int j = 0; j < lines; j++) {
	    line.valid = 0;
	    line.tag = 0;
	    set.lines[j] = line;
	}
    }

    return cache_mem;
}

int
returnLRU(struct cache_set set, int *E)
{
    int leastUsed = set.lines[0].counter;
    int LRU = 0, i = 0;

    for (; i < *E; i++) {
	if (set.lines[i].counter < leastUsed) {
	    LRU = i;
	    leastUsed = set.lines[i].counter;
	}
    }

    return LRU;
}

int
returnMRU(struct cache_set set, int *E)
{
    int mostUsed = set.lines[0].counter;
    int MRU = 0, i = 0;

    for (; i < *E; i++) {
	if (set.lines[i].counter > mostUsed) {
	    MRU = i;
	    mostUsed = set.lines[i].counter;
	}
    }

    return MRU;
}

int
canAddressInSet(struct cache_set set, int *E)
{
    for (int i = 0; i < *E; i++) {
	if (set.lines[i].valid == 0) return 1;
    }

    return 0;
}

int
returnAddressableLine(struct cache_set set, int *E)
{
    for (int i = 0; i < *E; i++) {
	if (set.lines[i].valid == 0) return i;
    }

    return 0;
}

int
hited(struct set_line line, unsigned long long int addr)
{
    return line.tag == addr && line.valid;
}

void
allocate(struct cache cache_mem, int *hits, int *misses, int *evicts, int *verbose, int *s, int *E, int *b, unsigned long long int addr)
{
    int did_hit = 0, i = 0;
    int tag_size = 64 - (*b + *s);
    unsigned long long int tag_addr = addr >> (*b + *s);
    unsigned long long set_index = (addr << (tag_size)) >> (tag_size + *b);

    struct cache_set set = cache_mem.sets[set_index];

    for (; i < *E; i++) {
	struct set_line line = set.lines[i];
	if (hited(line, tag_addr) == 1) {
	    *hits += 1;
	    did_hit = 1;

	    cache_mem.sets[set_index].lines[i].counter = cache_mem.sets[set_index].lines[returnMRU(set, E)].counter + 1;

	    break;
	}
    }

    if (did_hit == 0 && canAddressInSet(set, E) == 1) {
	*misses += 1;

	int new_line = returnAddressableLine(set, E);
	set.lines[new_line].valid = 1;
        set.lines[new_line].tag = tag_addr;

	cache_mem.sets[set_index].lines[new_line].counter = cache_mem.sets[set_index].lines[returnMRU(set, E)].counter + 1;
    }
    else if (did_hit == 0) {
	*misses += 1;
	*evicts += 1;

	int lru = returnLRU(set, E);
	set.lines[lru].tag = tag_addr;

	cache_mem.sets[set_index].lines[lru].counter = cache_mem.sets[set_index].lines[returnMRU(set, E)].counter + 1;
    }
}

void
clearCacheMem(struct cache cache_mem, long long sets, int lines)
{
    for (int i = 0; i < sets; i++) {
	struct cache_set set = cache_mem.sets[i];

	if (set.lines != NULL)
	    free(set.lines);	
    }

    if (cache_mem.sets != NULL)
	free(cache_mem.sets);
}

void
printHelp()
{
    printf("Usage: ./csim [-hv] -s <s> -E <E> -b <b> -t <tracefile>");
    printf("  -h: Optional help flag that prints usage info");
    printf("  -v: Optional verbose flag that displays trace info");
    printf("  -s <s>: Number of set index bits (S = 2s is the number of sets)");
    printf("  -E <E>: Associativity (number of lines per set)");
    printf("  -b <b>: Number of block bits (B = 2b is the block size)");
    printf("  -t <tracefile>: Name of the valgrind trace to replay");
}

int
main(int argc, char *argv[])
{
    struct cache cache_mem;

    int hits = 0, misses = 0, evicts = 0;
    int sets = 0, block_size = 0;

    int verbose = 0, s = 0, E = 0, b = 0, opt = 0;
    char *tracefile = NULL;

    while ((opt = getopt(argc, argv, "hvs:E:b:t:")) != -1) {
	switch (opt) {
	    case 'h':
		printHelp();
		exit(EXIT_SUCCESS);
	    case 'v':
		verbose = 1;
		break;
	    case 's':
		s = atoi(optarg);
		break;
	    case 'E':
		E = atoi(optarg);
		break;
	    case 'b':
		b = atoi(optarg);
		break;
	    case 't':
		tracefile = optarg;
		break;
	    default:
		fprintf(stderr, "Usage: %s [-h] help [-v] verbose [-s] sets [-E] associativity [-b] block size [-t] tracefile\n", argv[0]);
		exit(EXIT_FAILURE);
	}
    }

    sets = pow(2.0, s);
    block_size = pow(2.0, b);

    cache_mem = warmup(sets, E, block_size);

    FILE *fp;    
    unsigned long long int addr;
    int bytes;
    char valg;

    fp = fopen(tracefile, "r");
    if (fp != NULL) {
	while (fscanf(fp, " %c %llx,%d", &valg, &addr, &bytes) == 3) {
	    switch(valg) {
		case 'I':
		    break;
		case 'L':
		    allocate(cache_mem, &hits, &misses, &evicts, &verbose, &s, &E, &b, addr);
		    break;
		case 'S':
		    allocate(cache_mem, &hits, &misses, &evicts, &verbose, &s, &E, &b, addr);
		    break;
		case 'M':
		    allocate(cache_mem, &hits, &misses, &evicts, &verbose, &s, &E, &b, addr);
		    break;
		default:
		    break;
	    }
	}
    }

    printSummary(hits, misses, evicts);

    clearCacheMem(cache_mem, sets, E);

    fclose(fp);

    exit(EXIT_SUCCESS);
}
