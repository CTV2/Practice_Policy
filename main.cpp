#include <iostream>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/errno.h>
#include <linux/ptrace.h>
#include <sys/user.h>
#include <string.h>
#include <vector>
#include <unordered_map>
using namespace std;

int find_vic(unordered_map<int,int>& mem_sim) {
    // find min
    int min_val = -1;
    int min_page = -1;
    for(auto it = mem_sim.begin(); it != mem_sim.end(); it++) {
        if (min_val == -1) {
            min_val = it->second;
            min_page = it-> first;
            continue;
        }
        if (it->second < min_val) {
            min_val = it->second;
            min_page = it-> first;
        }
    }
    return min_page;
}


int fifo(vector<int>& mem_sim,bool versbose,int max_pages,int page){
    for (int i  = 0; i < mem_sim.size(); i++) {
        if (mem_sim[i] == page) {
            return 0;
        }
    }
    if (mem_sim.size() >= max_pages) {
        if (mem_sim.size() > 0) {
            mem_sim.erase(mem_sim.begin());
        }
    }
    mem_sim.push_back(page);
    return 1;
};

int lru (unordered_map<int,int>& mem_sim,bool versbose,int max_pages,int page,vector <int>& index){
    for(auto it = mem_sim.begin(); it != mem_sim.end(); it++) {
        if (it->first == page ) {
            for (int i  = 0; i < index.size(); i++) {
                if (index[i] == page) {
                    index.erase(index.begin() + i);
                    mem_sim.insert({page, 0});
                    index.push_back(page);
                    return 0;
                }
            }
        }
    }
    if (mem_sim.size() >= max_pages) {
        if (mem_sim.size() > 0) {
            mem_sim.erase(index[0]);
            if (index.size() > 0) {
                index.erase(index.begin());
            }
        }
    }
    mem_sim.insert({page, 0});
    index.push_back(page);
    return 1;
};

int lfu (unordered_map<int,int>& mem_sim,bool versbose,int max_pages,int page){
    for(auto it = mem_sim.begin(); it != mem_sim.end(); it++) {
        if (it->first == page ) {
            it->second += 1;
            return 0;
        }
    }

    if (mem_sim.size() >= max_pages) {
        if (mem_sim.size() > 0) {
            int index = find_vic(mem_sim);
            mem_sim.erase(index);
        }
    }
    mem_sim.insert({page, 0});
    return 1;
};


//user cmd is always after sim flags
int main(int argc, char* argv[]) {
    int max_pages = 10;
    int page = sysconf(_SC_PAGESIZE);
    bool quiet = false;
    bool verbose = false;
    int faults = 0;
    string policy = "";
    vector <string> args;
    vector <char*> cargs;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i],"-p") == 0) {
            if (argv[i+1] != NULL) {
                policy = argv[i+1];
                i++;
                //cout << policy << endl; //debug
                continue;
            }
        }
        if (strcmp(argv[i],"-n") == 0) {
            if (argv[i+1] != NULL) {
                max_pages = stoi(argv[i+1]);
                i++;
                //cout << max_pages << endl;
                continue;
            }
        }
        if (strcmp(argv[i],"-q") == 0) {
                quiet = true;
                continue;
            }
        if (strcmp(argv[i],"-v") == 0) {
            verbose = true;
            continue;
            }
        else {
            if (i > 0) {
                args.push_back(argv[i]);
            }
        }
        //printf("argv[%d] = %s\n", i, argv[i]);
    }
    if (sizeof(args) > 0) {
        for (auto &i : args) {
            cargs.push_back(&i[0]);
        }
    }
    cargs.push_back(NULL);
    int seq[] = {1,2,3,4,1,2,5,1,2,3,4,5};
    unordered_map<int,int> test;
    vector <int> test_index;
    int f = 0;
    for (int p : seq) f += lru(test, false, 3, p,test_index);
    cout << f << endl;   // expect 10; change 3 to 4 and expect 8
    pid_t ch_pid = fork();
    if (ch_pid == 0) {
        ptrace(static_cast<__ptrace_request>(PTRACE_TRACEME), getpid(), nullptr, nullptr);
        execvp(cargs[0], cargs.data());
        perror("execvp");
        exit(0);
    } else {
        // Wait for the child to stop before starting to trace its system calls
        wait(nullptr);
        perror("After first wait in parent");
        // if page policy...
        //vector <int> mem_sim;
        unordered_map<int, int> mem_sim;
        vector <int> index;
        while(true) {
            struct user_regs_struct regs;
            ptrace((__ptrace_request) PTRACE_GETREGS, ch_pid, NULL, &regs);
            int page_num = regs.rip/page; //calculate page num
            printf("Page Number: %d ",page_num);
            printf( "Mem Address: %llX\n", regs.rip );
            //faults += fifo(mem_sim,verbose,max_pages,page_num);
            ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);
            pid_t who = wait(nullptr);
            if (who == -1 || errno) break;
            }
        }
        //faults = fifo([1,2,3,4,1,2,5,1,2,3,4,5]);
        std::cout << "Number Of Faults: " << faults << std::endl;

    return 0;
}


