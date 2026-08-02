#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <unistd.h>
#include <limits.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>
#include <cstdlib>
#include <cstring>
#include <errno.h> 

void display_help(){
    std::cout << "----Built in commands----" << std::endl;
    std::cout << std::endl;
    std::cout << "pwd" << std::endl;
    std::cout << "cd" << std::endl;
    std::cout << "exit" << std::endl;
    std::cout << std::endl;
}

void display_pwd() {
    char cwd[PATH_MAX];
    if (getcwd(cwd, PATH_MAX) != nullptr) {
        std::cout << cwd << std::endl;
    } else {
        perror("getcwd");
    }
}

void change_directory(const std::vector<std::string>& arguments){
    if(arguments.empty()){
        std::cout << "Usage: cd <directory>" << std::endl;
        return;
    }
    if(chdir(arguments[0].c_str()) != 0){
        perror("chdir");
    }
}

void make_directory(const std::vector<std::string>& arguments) {
    if (arguments.empty()) {
        std::cout << "Usage: mkdir <directory>" << std::endl;
        return;
    }
    if (mkdir(arguments[0].c_str(), 0755) != 0) {
        perror("mkdir");
    }
}

void execute_external_command(const std::vector<std::string>& words){
    std::vector<char*> argv;
    argv.reserve(words.size() + 1);
    for (const auto& w : words) {
        argv.push_back(const_cast<char*>(w.c_str()));
    }
    argv.push_back(nullptr);
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return;
    }
    if (pid == 0) {
        if (execvp(argv[0], argv.data()) == -1) {
            // execvp only returns on error
            std::cerr << "msuwshell: " << argv[0] << ": " << strerror(errno) << std::endl;
            _exit(EXIT_FAILURE);   // important: use _exit() after a failed exec
        }
    } else {
        int status = 0;
        if (waitpid(pid, &status, 0) == -1) {
            perror("waitpid");
        }
    }
}

std::vector<std::string> parse_input(const std::string& input){
    std::vector<std::string> words;
    std::istringstream stream(input);
    std::string word;
    while (stream >> word) {
        words.push_back(word);
    }
    return words;
}

std::string get_input(){
    std::string prompt;
    std::cout << "MSUWSHELL>>> ";
    std::getline(std::cin, prompt);
    return prompt;
}

int main(){
    std::cout << "WELCOME__START-OF-SESSION__" << std::endl;
    while(true){
        std::string input = get_input();
        if(input == "exit"){
            std::cout << "GOODBYE__END-OF-SESSION__" << std::endl;
            break;
        }
        std::vector<std::string> words = parse_input(input);
        if(words.empty()){
            continue;
        }
        std::string command = words[0];
        std::vector<std::string> arguments(words.begin() + 1, words.end());

        if(command == "help"){
            display_help();
        }
        else if(command == "pwd"){
            display_pwd();
        }
        else if(command == "cd"){
            change_directory(arguments);
        }
        else if(command == "mkdir"){
            make_directory(arguments);
        }
        else if(command == "ls"){
            execute_external_command(words);
        }
        else{
            execute_external_command(words);
        }
    }
    return 0;
}
