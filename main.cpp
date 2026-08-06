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

std::vector<std::string> command_history;

void display_history() {
    if (command_history.empty()) {
        std::cout << "History is empty." << std::endl;
        return;
    }
    for (size_t i = 0; i < command_history.size(); ++i) {
        std::cout << " " << (i + 1) << "  " << command_history[i] << std::endl;
    }
}

void display_help(){
    std::cout << "----Built in commands----" << std::endl;
    std::cout << std::endl;
    std::cout << "pwd" << std::endl;
    std::cout << "cd" << std::endl;
    std::cout << "history" << std::endl;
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
bool execute_builtin_command(const std::string& command, const std::vector<std::string>& arguments) {
    if (command == "help") {
        display_help();
        return true;
    } else if (command == "pwd") {
        display_pwd();
        return true;
    } else if (command == "cd") {
        change_directory(arguments);
        return true;
    } else if (command == "mkdir") {
        make_directory(arguments);
        return true;
    } else if (command == "history") {
        display_history();
        return true;
    }
    return false;
}
void execute_single_command_node(const std::vector<std::string>& words) {
    std::vector<char*> argv;
    argv.reserve(words.size() + 1);
    for (const auto& w : words) {
        argv.push_back(const_cast<char*>(w.c_str()));
    }
    argv.push_back(nullptr);

    if (execvp(argv[0], argv.data()) == -1) {
        std::cerr << "msuwshell: " << argv[0] << ": " << strerror(errno) << std::endl;
        _exit(EXIT_FAILURE);
    }
}
void execute_pipeline(const std::vector<std::vector<std::string>>& pipeline) {
    size_t num_commands = pipeline.size();
    int pipefds[2 * (num_commands - 1)];
    for (size_t i = 0; i < num_commands - 1; ++i) {
        if (pipe(pipefds + i * 2) < 0) {
            perror("pipe");
            return;
        }
    }

    std::vector<pid_t> pids;
    for (size_t i = 0; i < num_commands; ++i) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return;
        }

        if (pid == 0) { 
            if (i > 0) {
                if (dup2(pipefds[(i - 1) * 2], STDIN_FILENO) < 0) {
                    perror("dup2 stdin");
                    _exit(EXIT_FAILURE);
                }
            }
            if (i < num_commands - 1) {
                if (dup2(pipefds[i * 2 + 1], STDOUT_FILENO) < 0) {
                    perror("dup2 stdout");
                    _exit(EXIT_FAILURE);
                }
            }

            for (size_t j = 0; j < 2 * (num_commands - 1); ++j) {
                close(pipefds[j]);
            }

            std::string cmd = pipeline[i][0];
            std::vector<std::string> args(pipeline[i].begin() + 1, pipeline[i].end());
            if (execute_builtin_command(cmd, args)) {
                _exit(EXIT_SUCCESS);
            }
            execute_single_command_node(pipeline[i]);
        } else {
            pids.push_back(pid);
        }
    }
    for (size_t j = 0; j < 2 * (num_commands - 1); ++j) {
        close(pipefds[j]);
    }
    for (pid_t pid : pids) {
        int status = 0;
        waitpid(pid, &status, 0);
    }
}

std::string get_prompt(){
    char cwd[PATH_MAX];
    if(getcwd(cwd, PATH_MAX) != nullptr){
        return std::string(cwd) + "$ ";
    }
    return "msuwshell$ ";
}

std::vector<std::string> parse_input(const std::string& input){
    std::vector<std::string> words;
    std::string current_word = "";
    bool in_quotes = false;
    for (size_t i = 0; i < input.length(); ++i) {
        char ch = input[i];
        if (ch == '"') {
            in_quotes = !in_quotes;
        } else if (ch == '|' && !in_quotes) {
            if (!current_word.empty()) {
                words.push_back(current_word);
                current_word.clear();
            }
            words.push_back("|");
        } else if (ch == ' ' && !in_quotes) {
            if (!current_word.empty()) {
                words.push_back(current_word);
                current_word.clear();
            }
        } else {
            current_word += ch;
        }
    }
    if (!current_word.empty()) {
        words.push_back(current_word);
    }
    return words;
}

std::string get_input(){
    std::string prompt;
    std::cout << get_prompt();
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
        if(!input.empty() && input.find_first_not_of(" \t\n\v\f\r") != std::string::npos){
            command_history.push_back(input);
        }
        std::vector<std::string> words = parse_input(input);
        if(words.empty()){
            continue;
        }
        std::vector<std::vector<std::string>> pipeline;
        std::vector<std::string> current_cmd;
        for (const auto& word : words) {
            if (word == "|") {
                if (!current_cmd.empty()) {
                    pipeline.push_back(current_cmd);
                    current_cmd.clear();
                }
            } else {
                current_cmd.push_back(word);
            }
        }
        if (!current_cmd.empty()) {
            pipeline.push_back(current_cmd);
        }
        if(pipeline.size() > 1){
            execute_pipeline(pipeline);
        } else {
            std::string command = pipeline[0][0];
            std::vector<std::string> arguments(pipeline[0].begin() + 1, pipeline[0].end());
            if (!execute_builtin_command(command, arguments)) {
                execute_pipeline(pipeline);
            }
        }
    }
    return 0;
}
