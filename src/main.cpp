#include <iostream>
#include <string>
#include <sstream>
#include <map>
#include <stdlib.h>
#include <vector>
#include <unistd.h>
#include <filesystem>
#include <sys/wait.h>
#include <limits.h> // For PATH_MAX
std::string findExecutableInPath(const std::string &executableName)
{
  /*
  Given an executable name, this function searches through the directories listed in path
  environment variable and returns the full path of the executable if found and is executable.
  Otherwise, it returns an empty string.
  */
  const char *name = "PATH";
  const char *env_p = getenv(name);
  if (env_p)
  {
    std::string pathEnv(env_p);
    std::stringstream sspath(pathEnv);
    std::string dir;
    while (std::getline(sspath, dir, ':'))
    {
      try
      {
        for (const auto &entry : std::filesystem::directory_iterator(dir))
        {

          if (entry.path().filename() != executableName)
            continue;
          std::filesystem::path filePath = std::filesystem::path(dir) / executableName;
          if (std::filesystem::exists(filePath) && access(filePath.c_str(), X_OK) == 0)
          {
            return filePath.string();
          }
        }
      }
      catch (const std::filesystem::filesystem_error &e)
      {
        continue;
      }
    }
  }
  return "";
}


int exitFromShell(const std::string &command)
{
  std::string firstWord;
  std::stringstream ss(command);
  ss >> firstWord;
  if (firstWord == "exit")
  {
    ss >> firstWord;
    if (firstWord == "0" || firstWord == "1")
    {
      return std::stoi(firstWord);
    }
    else
    {
      return 0;
    }
  }
  else
  {
    return -1; // Indicate that the command is not "exit"
  }
}

int pwdCommand(const std::string &command)
{
  if(command != "pwd")
  {
    return -1; // Indicate that the command is not "pwd"
  }
  auto path = std::filesystem::current_path(); //getting path
  std::cout << path.string() << std::endl;
  return 0;
  // char cwd[PATH_MAX];
  // if (getcwd(cwd, sizeof(cwd)) != nullptr)
  // {

  //   std::cout << cwd << std::endl;
  //   return 0;
  // }
  // else
  // {
  //  // perror("getcwd() error");
  //   return -1;
  // }
}

int cdCommand(const std::string &command)
{
  std::string word;
  std::stringstream ss(command);
  ss >> word;
  if(word != "cd")
  {
    return -1; // Indicate that the command is not "cd"
  }
  ss >> word;
  if(word=="~")
  {
    const char *env_p = getenv("HOME");
    word = std::string(env_p);
  }
  try
  {
    std::filesystem::current_path(word); //setting path
    /*
    filesystem handles both relative and absolute paths
    */
  }
  catch(const std::exception& e)
  {
    std::cerr<< "cd: "+word+": No such file or directory\n";
  }
  return 0;
  
}
int typeCommand(const std::string &command)
{

  std::string word;
  std::stringstream ss(command);
  ss >> word;
  if (word != "type")
  {
    return -1; // Indicate that the command is not "type"
  }
  ss >> word;

  std::map<std::string, std::string> commands = {
      {"echo", "builtin"},
      {"exit", "builtin"},
      {"type", "builtin"},
      {"pwd", "builtin"}};
  auto it = commands.find(word);
  if (it != commands.end())
  {
    std::cout << word << " is a shell " << it->second << "\n";
    return 0;
  }
  std::string path = findExecutableInPath(word);
  if (!path.empty())
  {
    std::cout << word << " is " << path << "\n";
    return 0;
  }

  std::cout << word + ": not found\n";

  return 0;
}
int runExecutable(const std::string &command)
{
  std::stringstream ss(command);
  std::string word;
  std::vector<std::string> argStrings; // store real string data
  std::vector<char *> args;            // store C-style char* pointers

  while (ss >> word)
  {
    argStrings.push_back(word);
  }

  // now convert to char* pointers (after strings are fully stored)
  for (auto &s : argStrings)
  {
    args.push_back(const_cast<char *>(s.c_str()));
  }
  args.push_back(nullptr);

  std::string path = findExecutableInPath(argStrings[0]);
  if (path.empty())
  {
    return -1;
  }

  pid_t pid = fork();
  if (pid < 0)
  {
    std::cerr << "Fork failed.\n";
    return 0;
  }
  else if (pid == 0)
  {
    execv(path.c_str(), args.data());
    perror("execv failed");
    _exit(1); // important: exit if execv fails
  }
  else
  {
    int status;
    waitpid(pid, &status, 0);
    return WEXITSTATUS(status);
  }
}

int echoCommand(const std::string &command)
{
  std::string firstWord;
  std::stringstream ss(command);
  ss >> firstWord;
  if (firstWord == "echo")
  {
    std::string toEcho;
    while (ss >> firstWord)
    {
      std::cout << firstWord << " ";
    }
    std::cout << "\n";
    return 0;
  }
  else
  {
    return -1; // Indicate that the command is not "echo"
  }
}
int main()
{

  while (1) // Infinite loop to simulate a shell prompt
  {
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
    std::cout << "$ ";
    std::string command;
    std::getline(std::cin, command);
    int cdCode = cdCommand(command);
    if (cdCode != -1)
    {
      continue;
    }
    int pwdCode = pwdCommand(command);
    if (pwdCode != -1)
    {
      continue;
    }
    int exitCode = exitFromShell(command);
    if (exitCode != -1)
    {
      return exitCode;
    }
    int echoCode = echoCommand(command);
    if (echoCode != -1)
    {
      continue;
    }
    int typeCode = typeCommand(command);
    if (typeCode != -1)
    {
      continue;
    }
    int runCode = runExecutable(command);
    if (runCode != -1)
    {
      continue;
    }
    

    std::cout << command << ": " << "command not found" << std::endl;
  }
}
