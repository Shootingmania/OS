#include "loader.h"

Elf32_Ehdr *ehdr;
Elf32_Phdr *phdr;
int fd;

/*
 * release memory and other cleanups
 */
void loader_cleanup() {
  free(ehdr);
  free(phdr);   // Details for teammate --- as of now only these from mem need cleanup
}

/*
 * Load and run the ELF executable file
 */
void load_and_run_elf(char* exe) {
  fd = open(exe, O_RDONLY);
  // If fd<0 that shows error
  if(fd<0){
    printf("open failed");
    exit(EXIT_FAILURE);
  }
  // 1. Load entire binary content into the memory from the ELF file.
  ehdr = (Elf32_Ehdr*)malloc(sizeof(Elf32_Ehdr)); // Creating memeory for ehdr which will store the binary contents
  int read_res = read(fd,ehdr,sizeof(Elf32_Ehdr));  // fd is file descriptor, ehdr is where we will store the data and the third parameter is the maximum bytes to be read 
  if(read_res<1){
    printf("File reading error");
    exit(EXIT_FAILURE);  //Error Handling;
  }
  //Reading ELF program header
  //lseek goes to the offset from where the file is to be read, since we want the program headers we start reading from starting offset e_phoff
  phdr=(Elf32_Phdr*)malloc(sizeof(Elf32_Phdr)*ehdr->e_phnum);
  int lseek_res = lseek(fd,ehdr->e_phoff,SEEK_SET); 
  if(lseek_res<0){
    printf("File reading error");
    exit(EXIT_FAILURE);  //Error Handling;
  }
  // we are reading and storing the data to phdr and since we have to store all the program counters we multiply the size needed with the number of program counters
  read_res=read(fd,phdr,sizeof(Elf32_Phdr)*ehdr->e_phnum);
  if(read_res<0){
    printf("File reading error");
    exit(EXIT_FAILURE);  //Error Handling;
  }
  // 2. Iterate through the PHDR table and find the section of PT_LOAD 
  //    type that contains the address of the entrypoint method in fib.c


  Elf32_Phdr *ptr_phdr;
  for(int j=0;j<ehdr->e_phnum;j++)
  {
      if(phdr[j].p_type==PT_LOAD && ehdr->e_entry>=phdr[j].p_vaddr && ehdr->e_entry<phdr[j].p_vaddr+phdr[j].p_memsz)
      //we loop through all program headers and check if
      //it is PT_LOAD and entrypoint is within virtual address and virtual address+size
      {
          ptr_phdr=&phdr[j];
          break;
      }
  }
  // 3. Allocate memory of the size "p_memsz" using mmap function 
  //    and then copy the segment content

  void *virtual_mem=mmap(NULL,ptr_phdr->p_memsz,PROT_READ | PROT_WRITE | PROT_EXEC,MAP_PRIVATE | MAP_ANONYMOUS,-1,0); 
  if(virtual_mem ==  MAP_FAILED)
  // check if memory allocation failed 
  {
      perror("mmap failed");
      exit(1);
  }
  // jump to the spot inside ELF binary where the code is
  lseek_res=lseek(fd, ptr_phdr->p_offset, SEEK_SET);
  if(lseek_res<0)
  {
      perror("lseek failed");
      exit(1);
  }

  //copy the program code from disc to allocted memory
  read_res=read(fd, virtual_mem, ptr_phdr->p_memsz);
  if (read_res<0){
    printf("Error reading the file\n");
    exit(1);
  }



  // 4. Navigate to the entrypoint address into the segment loaded in the memory in above step

  void *entrypoint_addr=(void *)((virtual_mem)+(ehdr->e_entry - ptr_phdr->p_vaddr));

  // 5. Typecast the address to that of function pointer matching "_start" method in fib.c.

  int (*_start)(void)=(int (*)(void))entrypoint_addr;
  
  // 6. Call the "_start" method and print the value returned from the "_start"
  int result = _start();
  printf("User _start return value = %d\n",result);

  if(munmap(virtual_mem, ptr_phdr->p_memsz)<0){
    printf("Unmapping Error");       // releasing the virtual_mem memory
  }

  close(fd); // closing the file descriptor
}
