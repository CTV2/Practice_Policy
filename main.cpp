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
        raise(SIGSTOP); // stop myself so the parent can start tracing
        char *args[] = {"./short-loop", NULL};
        execvp(args[0], args);
    } else {
        // Wait for the child to stop before starting to trace its system calls
        wait(nullptr);
        perror("After first wait in parent");
        while(true) {
            ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);
            pid_t who = wait(nullptr);
            struct user_regs_struct regs;
            if (errno)
                perror("After parent wait in loop");
            if (who == -1 || errno) break;
            // Get information about the current system call
            ptrace((__ptrace_request) PTRACE_GETREGS, ch_pid, NULL, &regs);
            int page_num = regs.rip/page;
            printf("Page Number: %d ",page_num);
            printf( "Mem Address: %llX\n", regs.rip );
            }
        }
        std::cout << "From Parent" << std::endl;

    return 0;
}
