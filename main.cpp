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

unsigned long long find_vic(unordered_map<unsigned long long,unsigned long long>& mem_sim,vector <unsigned long long>& index) {
    // find min
    unsigned long long min_val = -1;
    unsigned long long min_page = -1;
    for (int i  = 0; i < index.size(); i++) {
        if (min_val == -1) {
            min_val = mem_sim[index[i]];
            min_page = index[i];
        }
        else if (mem_sim[index[i]]< min_val) {
            min_val = mem_sim[index[i]];
            min_page = index[i];
        }
    }
    return min_page;
}

int clock_pol(unordered_map<unsigned long long,unsigned long long>& mem_sim,bool versbose,int max_pages,unsigned long long page,vector <unsigned long long>& index) {
    for (int i  = 0; i < index.size(); i++) { // found page
        if (index[i] == page) {
            mem_sim[index[i]] = 1;
            return 0;
        }
    }

    if (index.size() >= max_pages) { // page not found, check size left
        bool found = false;
        if (index.size() > 0) { // loop for zero clock
                while (true) {
                    if (found) {
                        break;
                    }
                    for (int i  = 0; i < index.size(); i++) { // check index and comp with
                        if (mem_sim[index[0]] == 0) { // if 0 remove
                            mem_sim.erase(index[0]);
                            index.erase(index.begin());
                            found = true;
                            break;
                        }
                        else {
                            unsigned long long temp  = index[0];
                            index.erase(index.begin());
                            index.push_back(temp);
                            mem_sim[temp] = 0;
                        }
                    }
                }
        }
    }
    index.push_back(page);
    mem_sim.insert({page,1});
    return 1;
}


int fifo(vector<unsigned long long>& mem_sim,bool versbose,int max_pages,unsigned long long page){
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

int lru (unordered_map<unsigned long long,unsigned long long>& mem_sim,bool versbose,int max_pages,unsigned long long page,vector <unsigned long long>& index){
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

int lfu (unordered_map<unsigned long long,unsigned long long>& mem_sim,bool versbose,int max_pages,unsigned long long page,vector <unsigned long long>& index){
    for(auto it = mem_sim.begin(); it != mem_sim.end(); it++) {
        if (it->first == page ) {
            it->second += 1;
            return 0;
        }
    }

    if (mem_sim.size() >= max_pages) {
        if (mem_sim.size() > 0) {
            unsigned long long victim = find_vic(mem_sim, index);
            mem_sim.erase(victim);
            for (int i  = 0; i < index.size(); i++) {
                if (index[i] == victim) {
                    index.erase(index.begin()+i);
                }
            }
        }
    }
    mem_sim.insert({page, 0});
    index.push_back(page);
    return 1;
};


//user cmd is always after sim flags
int main(int argc, char* argv[]) {
    unsigned long long curr_page = 0;
    int max_pages = 10;
    unsigned long long page = sysconf(_SC_PAGESIZE);
    bool quiet = false;
    bool verbose = false;
    int faults = 0;
    int arg_start = argc;
    int ref = 0;
    string policy = "";
    vector <string> args;
    vector <char*> cargs;
    for (int i = 1; i < argc; i++) {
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
            arg_start = i;
            break;
        }
    }
    for (int j = arg_start; j < argc; j++) {
        if (j > 0) {
            args.push_back(argv[j]);
        }
    };

    if (sizeof(args) > 0) {
        for (auto &i : args) {
            cargs.push_back(&i[0]);
        }
    }
    cargs.push_back(NULL);
    pid_t ch_pid = fork();
    if (ch_pid == 0) {
        ptrace(static_cast<__ptrace_request>(PTRACE_TRACEME), getpid(), nullptr, nullptr);
        execvp(cargs[0], cargs.data());
        perror("execvp");
        exit(0);
    } else {
        // Wait for the child to stop before starting to trace its system calls
        wait(nullptr);
        // if page policy...
        vector <unsigned long long> mem_sim_fifo;
        unordered_map<unsigned long long, unsigned long long> mem_sim;
        vector <unsigned long long> index;
        int status;
        while(true) {
            ref += 1;
            struct user_regs_struct regs;
            ptrace((__ptrace_request) PTRACE_GETREGS, ch_pid, NULL, &regs);
            unsigned long long page_num = regs.rip/page; //calculate page num;
            if (verbose) {
                if (curr_page != page_num) {
                    curr_page = page_num;
                    printf("[%d/%d] At: %llX Page: %llX\n",ref,faults,regs.rip,page_num);
                }
                else {
                    printf("[%d/%d] At: %llX\n",ref,faults,regs.rip);
                }
            }else if (!quiet) {
                if (curr_page != page_num) {
                    curr_page = page_num;
                    printf("[%d/%d] At: %llX Page: %llX\n",ref,faults,regs.rip,page_num);
                }
            }
            //printf( "Mem Address: %llX\n", regs.rip);
            // Pick Page Policy
                if (policy== "fifo") {
                    faults += fifo(mem_sim_fifo,verbose,max_pages,page_num);
                }
                else if (policy == "lru") {
                    faults += lru(mem_sim,verbose,max_pages,page_num,index);
                }
                else if (policy == "lfu") {
                    faults += lfu(mem_sim,verbose,max_pages,page_num,index);
                }
                else if (policy == "clock") {
                    faults += clock_pol(mem_sim,verbose,max_pages,page_num,index);
                }
                else{
                    faults += fifo(mem_sim_fifo,verbose,max_pages,page_num);
                }


            ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);
            waitpid(ch_pid, &status, 0);
            if (WIFEXITED(status) || WIFSIGNALED(status))
                break;
            }
        }
    printf("Page Allocation: %d, RefCount: %d, Page Faults: %d (%.4f%%)\n",
       max_pages, ref, faults, (double)faults / (ref) * 100);
}



