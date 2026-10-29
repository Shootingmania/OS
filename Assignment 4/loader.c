#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <elf.h>

#define PAGE_SIZE 4096UL
#define PAGE_ALIGN_DOWN(x) ((x) & ~(PAGE_SIZE - 1))
#define PAGE_ALIGN_UP(x)   (((x) + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1))

Elf32_Ehdr *ehdr;
Elf32_Phdr *phdr;
int fd;

static void **mapped_pages = NULL;      // address of every page we mmap'd (needed for cleanup)
static size_t max_pages = 0;            // upper bound on pages we can ever map
static unsigned long page_faults = 0;   // number of SIGSEGVs handled
static unsigned long page_allocs = 0;   // number of pages mmap'd
static unsigned long frag_bytes = 0;

static void handler_die(const char *msg) {
  write(2, msg, strlen(msg));
  _exit(1);
}

static void segv_handler(int sig, siginfo_t *si, void *ctx) {
  (void)sig; (void)ctx;
  uintptr_t addr = (uintptr_t)si->si_addr;   // address that caused the fault
  page_faults++;
 
  // If the faulting address inside any PT_LOAD segment
  int valid = 0;
  for (int j = 0; j < ehdr->e_phnum; j++) {
    if (phdr[j].p_type == PT_LOAD &&
        addr >= phdr[j].p_vaddr &&
        addr <  phdr[j].p_vaddr + phdr[j].p_memsz) {
      valid = 1;
      break;
    }
  }
  if (!valid)
    handler_die("Segmentation fault: address not in any loadable segment\n");
 
  if (page_allocs >= max_pages)
    handler_die("Internal error: page bookkeeping full\n");
 
  // Map exactly ONE page at the page-aligned faulting address.
  // MAP_FIXED: the program was linked for these exact virtual addresses,
  // so the page must appear AT that address (the old code let the OS choose).
  uintptr_t page = PAGE_ALIGN_DOWN(addr);
  void *m = mmap((void *)page, PAGE_SIZE, PROT_READ | PROT_WRITE | PROT_EXEC,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  if (m == MAP_FAILED)
    handler_die("mmap failed in page fault handler\n");
  mapped_pages[page_allocs++] = m;
 
  // Fill the page from every PT_LOAD segment overlapping it
  // (two segments can share one page, so loop over all of them).
  uintptr_t covered = 0;   // bytes of this page that belong to a segment
  for (int j = 0; j < ehdr->e_phnum; j++) {
    if (phdr[j].p_type != PT_LOAD) continue;
    uintptr_t seg_start = phdr[j].p_vaddr;
    uintptr_t mem_end   = seg_start + phdr[j].p_memsz;
    uintptr_t file_end  = seg_start + phdr[j].p_filesz;
 
    uintptr_t lo = page > seg_start ? page : seg_start;
    uintptr_t hi = (page + PAGE_SIZE) < mem_end ? (page + PAGE_SIZE) : mem_end;
    if (lo >= hi) continue;          // this segment doesn't touch this page
    covered += hi - lo;
 
    // Only the file-backed part (p_filesz) is copied; p_memsz > p_filesz is .bss (zeros)
    uintptr_t fhi = (page + PAGE_SIZE) < file_end ? (page + PAGE_SIZE) : file_end;
    if (fhi > lo) {
      // pread = lseek+read in one call, safe in a signal handler, doesn't move fd offset
      ssize_t n = pread(fd, (void *)lo, fhi - lo, phdr[j].p_offset + (lo - seg_start));
      if (n != (ssize_t)(fhi - lo))
        handler_die("Error reading segment from file\n");
    }
  }
  // Part of the page not used by any segment = internal fragmentation
  frag_bytes += PAGE_SIZE - covered;
}
 
/*
 * release memory and other cleanups
 */
void loader_cleanup() {
  for (size_t i = 0; i < page_allocs; i++)
    munmap(mapped_pages[i], PAGE_SIZE);
  free(mapped_pages);
  mapped_pages = NULL;
 
  free(ehdr);
  free(phdr);
 
  if (fd >= 0) close(fd);
}

void load_and_run_elf(char* exe) {
  fd = open(exe, O_RDONLY);
  // If fd<0 that shows error
  if(fd<0){
    printf("open failed");
    exit(EXIT_FAILURE);
  }
  // 1. Load entire binary content into the memory from the ELF file.
  ehdr = (Elf32_Ehdr*)malloc(sizeof(Elf32_Ehdr)); // Creating memeory for ehdr which will store the binary contents
  //malloc check
  if (ehdr == NULL) {
    printf("malloc failed\n");
    exit(EXIT_FAILURE);
  }

  int read_res = read(fd,ehdr,sizeof(Elf32_Ehdr));
  if(read_res != (int)sizeof(Elf32_Ehdr)){
    printf("File reading error");
    exit(EXIT_FAILURE);  //Error Handling;
  }
 
  //Reading ELF program header
  //lseek goes to the offset from where the file is to be read, since we want the program headers we start reading from starting offset e_phoff
  phdr=(Elf32_Phdr*)malloc(sizeof(Elf32_Phdr)*ehdr->e_phnum);
  //malloc check
  if (phdr == NULL) {
    printf("malloc failed\n");
    exit(EXIT_FAILURE);
  }
  int lseek_res = lseek(fd,ehdr->e_phoff,SEEK_SET); 
  if(lseek_res<0){
    printf("File reading error");
    exit(EXIT_FAILURE);  //Error Handling;
  }
  // we are reading and storing the data to phdr and since we have to store all the program counters we multiply the size needed with the number of program counters
  read_res=read(fd,phdr,sizeof(Elf32_Phdr)*ehdr->e_phnum);
  if(read_res != (int)(sizeof(Elf32_Phdr)*ehdr->e_phnum)){
    printf("File reading error");
    exit(EXIT_FAILURE);  //Error Handling;
  }
 

 
  //compute max pages we could ever map, allocate the tracking array NOW, because malloc must not be called inside the signal handler
  for (int j = 0; j < ehdr->e_phnum; j++) {
    if (phdr[j].p_type == PT_LOAD)
      max_pages += (PAGE_ALIGN_UP(phdr[j].p_vaddr + phdr[j].p_memsz) -
                    PAGE_ALIGN_DOWN(phdr[j].p_vaddr)) / PAGE_SIZE;
  }
  mapped_pages = (void **)malloc(sizeof(void *) * (max_pages ? max_pages : 1));
  if (mapped_pages == NULL) {
    printf("malloc failed\n");
    exit(EXIT_FAILURE);
  }
 
  //ADDED: install the SIGSEGV (page fault) handler
  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_sigaction = segv_handler;   // 3-arg handler so we can read si_addr
  sa.sa_flags = SA_SIGINFO;
  sigemptyset(&sa.sa_mask);
  if (sigaction(SIGSEGV, &sa, NULL) < 0) {
    perror("sigaction failed");
    exit(EXIT_FAILURE);
  }
 
  // 4. Navigate to the entrypoint address into the segment loaded in the memory in above step
  void *entrypoint_addr=(void *)(uintptr_t)ehdr->e_entry;
 
  // 5. Typecast the address to that of function pointer matching "_start" method in fib.c.
 
  int (*_start)(void)=(int (*)(void))entrypoint_addr;
  
  // 6. Call the "_start" method and print the value returned from the "_start"
  int result = _start();
  printf("User _start return value = %d\n",result);
 
//required statistics
  printf("Total page faults: %lu\n", page_faults);
  printf("Total page allocations: %lu\n", page_allocs);
  printf("Total internal fragmentation: %.2f KB\n", frag_bytes / 1024.0);
}

int main(int argc, char **argv) {
    if (argc != 2) {
        printf("Usage: %s <ELF Executable>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    load_and_run_elf(argv[1]);
    loader_cleanup();

    return 0;
}