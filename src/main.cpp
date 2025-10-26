#include <filesystem>
#include <iostream>
#include <limits.h> // For PATH_MAX
#include <map>
#include <stdlib.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include <fcntl.h>

// Parses a shell-like command string into args with support for
// single/double quotes and backslash escaping.
void parseArgs(const std::string &command, std::vector<std::string> &args)
{
  args.clear();
  std::string current;
  bool in_single = false;
  bool in_double = false;
  bool escaped = false;

  for (size_t i = 0; i < command.size(); ++i)
  {
    char c = command[i];

    if (escaped)
    {
      // Handle backslash contextually
      if (in_single)
      {
        // In single quotes, backslash is literal
        current += '\\';
        current += c;
      }
      else if (in_double)
      {
        // In double quotes, only certain chars are escaped
        if (c == '"' || c == '\\' || c == '$' || c == '`')
          current += c;
        else
        {
          current += '\\';
          current += c;
        }
      }
      else
      {
        // Outside quotes: backslash escapes the next char
        current += c;
      }
      escaped = false;
    }
    else if (c == '\\')
    {
      escaped = true;
    }
    else if (c == '\'' && !in_double)
    {
      in_single = !in_single;
    }
    else if (c == '"' && !in_single)
    {
      in_double = !in_double;
    }
    else if (std::isspace(static_cast<unsigned char>(c)) && !in_single && !in_double)
    {
      if (!current.empty())
      {
        args.push_back(current);
        current.clear();
      }
    }
    else
    {
      current += c;
    }
  }

  if (!current.empty())
    args.push_back(current);
}

// int redir_stdout(std::string fl_nm)
// {
//   int fd = open(fl_nm.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
//   if (fd == -1)
//   {
//     perror("open failed");
//     return INT_MIN;
//   }
//   int saved_stdout = dup(STDOUT_FILENO);
//   dup2(fd, STDOUT_FILENO);
//   close(fd);
//   return saved_stdout;
// }
// int redis_stderr(std::string fl_nm)
// {
//   int fd = open(fl_nm.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
//   if (fd == -1)
//   {
//     perror("open failed");
//     return INT_MIN;
//   }
//   int saved_stderr = dup(STDERR_FILENO);
//   dup2(fd, STDERR_FILENO);
//   close(fd);
//   return saved_stderr;
// }

int redis_handler(int redis_arg,std::string &fl_nm,int trunc= O_TRUNC)
{
  int fd = open(fl_nm.c_str(), O_WRONLY | O_CREAT | trunc, 0644);
  if (fd == -1)
  {
    perror("open failed");
    return INT_MIN;
  }
  int saved_fd = dup(redis_arg);
  dup2(fd, redis_arg);
  close(fd);
  return saved_fd;
}
void redis_end(int redis_arg,int saved_fd)
{
  dup2(saved_fd, redis_arg);
  close(saved_fd);
}
// void redir_close_stdout(int saved_stdout)
// {
//   dup2(saved_stdout, STDOUT_FILENO);
//   close(saved_stdout);
// }
// void redis_close_stderr(int saved_stderr)
// {
//   dup2(saved_stderr, STDERR_FILENO);
//   close(saved_stderr);
// }


    std::string
    findExecutableInPath(const std::string &executableName)
{
  /*
  Given an executable name, this function searches through the directories
  listed in PATH environment variable and returns the full path of the
  executable if found and is executable. Otherwise, it returns an empty string.
  */

  // If name has a slash, treat it as a path and check executability directly.
  if (executableName.find('/') != std::string::npos)
  {
    std::filesystem::path fp(executableName);
    if (std::filesystem::exists(fp) &&
        access(fp.c_str(), X_OK) == 0)
    {
      return fp.string();
    }
    return "";
  }

  const char *env_p = getenv("PATH");
  if (!env_p)
    return "";

  std::string pathEnv(env_p);
  std::stringstream sspath(pathEnv);
  std::string dir;
  while (std::getline(sspath, dir, ':'))
  {
    if (dir.empty())
      continue;
    try
    {
      for (const auto &entry : std::filesystem::directory_iterator(dir))
      {
        if (entry.path().filename() != executableName)
          continue;
        std::filesystem::path filePath =
            std::filesystem::path(dir) / executableName;
        if (std::filesystem::exists(filePath) &&
            access(filePath.c_str(), X_OK) == 0)
        {
          return filePath.string();
        }
      }
    }
    catch (const std::filesystem::filesystem_error &)
    {
      continue;
    }
  }
  return "";
}

int exitFromShell(const std::vector<std::string> &args)
{
  if (args.empty() || args[0] != "exit")
    return -1;

  if (args.size() >= 2)
  {
    if (args[1] == "0" || args[1] == "1")
    {
      return std::stoi(args[1]);
    }
    else
    {
      return 0;
    }
  }
  return 0;
}

int pwdCommand(const std::vector<std::string> &args)
{
  if (args.empty() || args[0] != "pwd")
    return -1;

  auto path = std::filesystem::current_path();
  std::cout << path.string() << std::endl;
  return 0;
}

int cdCommand(const std::vector<std::string> &args)
{
  if (args.empty() || args[0] != "cd")
    return -1;

  std::string target;
  if (args.size() == 1)
  {
    const char *home = getenv("HOME");
    if (home)
      target = std::string(home);
  }
  else
  {
    target = args[1] == "~" ? std::string(getenv("HOME") ? getenv("HOME") : "")
                            : args[1];
  }

  if (target.empty())
  {
    std::cerr << "cd: HOME not set\n";
    return 0;
  }

  try
  {
    std::filesystem::current_path(target);
  }
  catch (const std::exception &)
  {
    std::cerr << "cd: " << target << ": No such file or directory\n";
  }
  return 0;
}

int echoCommand(const std::vector<std::string> &args)
{
  if (args.empty() || args[0] != "echo")
    return -1;

  // Everything after "echo" is printed as-is (already parsed by parseArgs).
  for (size_t i = 1; i < args.size(); ++i)
  {
    if (i > 1)
      std::cout << " ";
    std::cout << args[i];
  }
  std::cout << "\n";
  return 0;
}

int typeCommand(const std::vector<std::string> &args)
{
  if (args.empty() || args[0] != "type")
    return -1;

  if (args.size() < 2)
  {
    std::cerr << "type: missing operand\n";
    return 0;
  }

  const std::string &word = args[1];

  std::map<std::string, std::string> builtins = {
      {"echo", "builtin"}, {"exit", "builtin"}, {"type", "builtin"}, {"pwd", "builtin"}, {"cd", "builtin"}};

  auto it = builtins.find(word);
  if (it != builtins.end())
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

  std::cout << word << ": not found\n";
  return 0;
}

int runExecutable(const std::vector<std::string> &args)
{
  if (args.empty())
    return -1;

  std::string path = findExecutableInPath(args[0]);
  if (path.empty())
  {
    return -1; // not found; let caller print "command not found"
  }

  // Build argv array
  std::vector<char *> argv;
  argv.reserve(args.size() + 1);
  for (const auto &s : args)
  {
    argv.push_back(const_cast<char *>(s.c_str()));
  }
  argv.push_back(nullptr);

  pid_t pid = fork();
  if (pid < 0)
  {
    std::cerr << "Fork failed.\n";
    return 0;
  }
  else if (pid == 0)
  {
    execv(path.c_str(), argv.data());
    perror("execv failed");
    _exit(1);
  }
  else
  {
    int status = 0;
    if (waitpid(pid, &status, 0) < 0)
    {
      perror("waitpid failed");
      return 0;
    }
    if (WIFEXITED(status))
    {
      return WEXITSTATUS(status);
    }
    return 0;
  }
}

int main()
{

  while (1)
  {
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
    std::cout << "$ " << std::flush;

    std::string line;
    if (!std::getline(std::cin, line))
      break;

    if (line.empty())
      continue;

    std::vector<std::string> args;
    parseArgs(line, args);

    int redis_arg = -1;
    int argSize = args.size();
    int saved_fd = INT_MIN;
    int trunc = O_TRUNC;

    if (argSize >= 2)
    {
      if ((args[argSize - 2] == ">" || args[argSize - 2] == "1>" || args[argSize - 2] == ">>" || args[argSize - 2] == "1>>"))
      {
        redis_arg = STDOUT_FILENO;
        if(args[argSize - 2] == ">>" || args[argSize - 2] == "1>>")
        {
          trunc = O_APPEND;
        }
      }
      else if (args[argSize - 2] == "2>" || args[argSize - 2] == "2>>")
      {
        redis_arg = STDERR_FILENO;
        if(args[argSize - 2] == "2>>")
        {
          trunc = O_APPEND;
        }
      }
    }
    if(redis_arg !=-1)
    {
      
      saved_fd = redis_handler(redis_arg,args[argSize - 1],trunc);
      args.pop_back();
      args.pop_back();
    }


    if (args.empty())
      continue;

    int code = -1;

    code = cdCommand(args);
    if (code == -1)
      code = pwdCommand(args);
    if (code == -1)
      code = exitFromShell(args);
    if (code == -1)
      code = echoCommand(args);
    if (code == -1)
      code = typeCommand(args);
    if (code == -1)
      code = runExecutable(args);
    if (code == -1)
    {
      std::cout << args[0] << ": command not found\n";
    }
    if(redis_arg!=-1)
    {
      std::cout.flush();
      redis_end(redis_arg,saved_fd);
      std::cout.flush();
    }

    if (code >= 0 && args[0] == "exit")
    {
      return code;
    }
  }
  return 0;
}
