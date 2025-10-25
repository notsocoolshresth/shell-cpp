#include <iostream>
#include <string>
#include <sstream>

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

int EchoCommand(const std::string& command) {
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
    int echoCode = EchoCommand(command);
    if(echoCode != -1) {
      continue;
    }
    
    std::cout<<command<<": "<<"command not found"<<std::endl;
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
  }
}
