#include <iostream>
#include <string>
#include <sstream>
#include <map>
#include <stdlib.h>
#include <vector>
#include <unistd.h> 
#include <filesystem>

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
                
                  if(entry.path().string().substr(size(dir)+1) != word)continue;
                  const char* path_name = entry.path().string().c_str();
                  if (! access (path_name, X_OK))
                  {
                    std::cout<<word<<" is "<<entry.path().string()<<"\n";
                    return 0;
                  }
              }
          } catch (const std::filesystem::filesystem_error& e) {
             continue;
          }
        }
    }
    auto it = commands.find(word);
    if(it != commands.end()) {
        std::cout << word << " is a shell " << it->second << "\n";
    } else {
        std::cout << word + ": not found\n";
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
  // Flush after every std::cout / std:cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;
   
  // TODO: Uncomment the code below to pass the first stage
  while(1) // Infinite loop to simulate a shell prompt
  {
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

    std::cout<<command<<": "<<"command not found"<<std::endl;
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
  }
}
