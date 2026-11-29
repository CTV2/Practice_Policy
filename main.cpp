#include <iostream>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/errno.h>
#include <linux/ptrace.h>
#include <sys/user.h>

int main(int argc, char* argv[]) {
    int page = (size_t)sysconf(_SC_PAGESIZE);
    pid_t ch_pid = fork();
    if (ch_pid == 0) {
        // Tell parent to trace this process
        ptrace(static_cast<__ptrace_request>(PTRACE_TRACEME), getpid(), nullptr, nullptr);
        //char *args[] = {"./short-loop", NULL};
        for (int i = 0; i < argc; i++)
            printf("argv[%d] = %s\n", i, argv[i]);
        execvp(argv[1], &argv[1]);
        perror("execvp");
        exit(0);
        //raise(SIGSTOP);
    } else {
        // Wait for the child to stop before starting to trace its system calls
        wait(nullptr);
        perror("After first wait in parent");
        while(true) {
            struct user_regs_struct regs;
            ptrace((__ptrace_request) PTRACE_GETREGS, ch_pid, NULL, &regs);
            int page_num = regs.rip/page; //calculate page num
            printf("Page Number: %d ",page_num);
            printf( "Mem Address: %llX\n", regs.rip );

            ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);
            pid_t who = wait(nullptr);
            if (who == -1 || errno) break;
            }
        }
        std::cout << "From Parent" << std::endl;

    return 0;
}
