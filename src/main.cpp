#include <iostream>
#include <string>
#include <sstream>
#include <map>
#include <stdlib.h>
#include <vector>
#include <unistd.h> 
#include <filesystem>
#include <sys/wait.h>
std::string findExecutableInPath(const std::string& executableName) {
  /*
  Given an executable name, this function searches through the directories listed in path 
  environment variable and returns the full path of the executable if found and is executable.
  Otherwise, it returns an empty string.
  */
    const char *name = "PATH";
    const char *env_p = getenv(name);
    if(env_p)
    {
        std::string pathEnv(env_p);
        std::stringstream sspath(pathEnv);
        std::string dir;
        while (std::getline(sspath, dir, ':'))
        {
          try {
              for (const auto& entry : std::filesystem::directory_iterator(dir)) {
                
                  if(entry.path().string().substr(size(dir)+1) != executableName)continue;
                  const char* path_name = entry.path().string().c_str();
                  
                    return entry.path().string();
                  
              }
          } catch (const std::filesystem::filesystem_error& e) {
             continue;
          }
        }
    }
    return "";
}

int exitFromShell(const std::string& command) {
    std::string firstWord;
    std::stringstream ss(command);
    ss >> firstWord; 
    if(firstWord == "exit") {
      ss>>firstWord;
      if(firstWord=="0" || firstWord=="1"){
        return std::stoi(firstWord);
      }
      else{
        return 0;
      }
    }
    else {
      return -1; // Indicate that the command is not "exit"
    }
}
int typeCommand(const std::string& command) {

    std::string word;
    std::stringstream ss(command);
    ss >> word;
    if(word != "type") {
        return -1; // Indicate that the command is not "type"
    }
    ss >> word;
       
    std::map<std::string, std::string> commands = {
        {"echo", "builtin"},
        {"exit", "builtin"},
        {"type", "builtin"}
    };
    auto it = commands.find(word);
    if(it != commands.end()) {
    std::cout << word << " is a shell " << it->second << "\n";
    return 0;
    }
    std::string path = findExecutableInPath(word);
    if(!path.empty()) {
        std::cout << word << " is " << path << "\n";
        return 0;
    }

    std::cout << word + ": not found\n";
    
    return 0;
}
int  runExecutable(const std::string& command)
{
    std::string word;
    std::stringstream ss(command);
    ss >> word;

    std::string path = findExecutableInPath(word);
    if(path == "") {
        return -1; // Executable not found
    }
    std::vector<char*> args;
  
    args.push_back(const_cast<char*>(word.c_str()));
    while((ss>>word))
    {
      args.push_back(const_cast<char*>(word.c_str()));
    }
    args.push_back(nullptr); // Null-terminate the arguments array
    std::cout<<"Printing args for execv:\n";
    for(size_t i=0;i<args.size()-1;i++)
    {
      std::cout<<args[i]<<" ";
    }
    std::cout<<"\n";
    
    pid_t pid = fork();
    if (pid < 0) {
        std::cerr << "Fork failed Couldnt run program\n";
        return 0 ;
    }
    else if(pid==0)
    {
        execv(path.c_str(), args.data());
    }
    else if (pid > 0) {
        // Parent process
        int status;
        waitpid(pid, &status, 0);
        return 0;
    }
    return 0;
}

int echoCommand(const std::string& command) {
    std::string firstWord;
    std::stringstream ss(command);
    ss >> firstWord; 
    if(firstWord == "echo") {
      std::string toEcho;
      while(ss>>firstWord)
      {
        std::cout<<firstWord<<" ";
      } 
      std::cout<<"\n";
      return 0;
    }
    else {
      return -1; // Indicate that the command is not "echo"
    }
}
int main() {

  while(1) // Infinite loop to simulate a shell prompt
  {
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
    std::cout << "$ ";
    std::string command;
    std::getline(std::cin, command);
    int exitCode = exitFromShell(command);
    if(exitCode != -1) {
      return exitCode;
    }
    int echoCode = echoCommand(command);
    if(echoCode != -1) {
      continue;
    }
    int typeCode = typeCommand(command);
    if(typeCode != -1) {
      continue;
    }
    int runCode = runExecutable(command);
    if(runCode != -1) {
      continue;
    }

    std::cout<<command<<": "<<"command not found"<<std::endl;
  }
}
