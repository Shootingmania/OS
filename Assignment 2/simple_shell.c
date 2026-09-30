#include <stdio.h>


void shell_loop();
char* read_user_input();
int launch(char* command);
int create_process_and_run(char* command);

int main(){
    return 0;
}

void shell_loop(){
    int status;
    do{
        printf("iiitd@group5:~$");
        char* command=read_user_input();
        status=launch_command();
    }while(status);
}

int launch (char *command) {
    int status;
    status = create_process_and_run(command);
    return status;
}