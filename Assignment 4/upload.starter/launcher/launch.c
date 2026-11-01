#include "../loader/loader.h"
#include <stdbool.h>

// checking if the elf is valid or not
bool checkelffile(char *exe ){
  bool res;
  int fd = open(exe,O_RDONLY);
  if(fd<0){
    printf("Error opening the file");  // checking if ELF file is opening or not
    return false;
  }

  Elf32_Ehdr *ehdr = malloc(sizeof(Elf32_Ehdr));
  if(ehdr==NULL){
    printf("Malloc Error");      // checking if memory is allocated in the heap or not
    close(fd);
    return false;
  }

  int read_result = read(fd,ehdr,sizeof(Elf32_Ehdr));
  if(read_result<0){
    printf("Error reading the file");   // checking if there's any problem in reading the file
      close(fd);
      free(ehdr);
      return false;
    }

  if (ehdr->e_ident[EI_MAG0] != ELFMAG0 || ehdr->e_ident[EI_MAG1] != ELFMAG1 || ehdr->e_ident[EI_MAG2] != ELFMAG2 || ehdr->e_ident[EI_MAG3] != ELFMAG3) {
        close(fd);
        free(ehdr);        // To check if the file is an ELF file
        return false;
    }

    if (ehdr->e_ident[EI_CLASS] != ELFCLASS32) {
        printf("ELF file is not 32 bit");
        close(fd);                         // Checking if the ELF file is 32 bit
        free(ehdr);
        return false;
    }

    close(fd);
    free(ehdr);

    return true;

}


int main(int argc, char** argv) 
{
  if(argc != 2) {
    printf("Usage: %s <ELF Executable> \n",argv[0]);
    exit(1);
  }
  // 1. carry out necessary checks on the input ELF file
  bool checkelffile_res = checkelffile(argv[1]);
  if (checkelffile_res == false){
    printf("Not a valid ELF file\n");
    exit(1);
  }
  // 2. passing it to the loader for carrying out the loading/execution
  load_and_run_elf(argv[1]);
  // 3. invoke the cleanup routine inside the loader  
  loader_cleanup();
  return 0;
}
