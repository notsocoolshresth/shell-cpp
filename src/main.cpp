#include <iostream>
#include <string>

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
    std::cout<<command<<": "<<"command not found"<<std::endl;
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
  }
}
