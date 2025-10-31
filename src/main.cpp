#include <filesystem>  //for directory iteration
#include <iostream>
#include <limits.h>  //for INT_MIN
#include <map>
#include <stdlib.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>  //for fork, exec, dup etc
#include <vector>
#include <fcntl.h>   //for redirection flags
#include <functional> // for std::function<void(...)>
#include <sstream>   //for stringstream
#include <readline/readline.h> //for tab completion
#include <readline/history.h> //for command history
#include <cctype> //for isdigit

// ---------------------------------------------
// Trie Implementation
// ---------------------------------------------

int echoCommand(const std::vector<std::string> &args);
int exitShell(const std::vector<std::string> &args);
int typeCommand(const std::vector<std::string> &args);
int pwdCommand(const std::vector<std::string> &args);
int cdCommand(const std::vector<std::string> &args);
int historyCommand(const std::vector<std::string> &args);
int last_added_history_index = 0;
std::map<std::string, std::function<int(const std::vector<std::string>)>> builtins = {
    {"echo", echoCommand},
    {"exit", exitShell},
    {"type", typeCommand},
    {"pwd", pwdCommand},
    {"cd", cdCommand},
    {"history", historyCommand}
};
struct trie
{
  bool isEnd;
  std::map<char, trie *> children;
  trie() : isEnd(false) {}
};

class Trie
{
private:
  trie *root;

public:
  Trie() { root = new trie(); } 

  void insert(const std::string &word)
  {
    trie *node = root;
    for (char c : word)
    {
      if (node->children.find(c) == node->children.end())
      {
        node->children[c] = new trie();
      }
      node = node->children[c];
    }
    node->isEnd = true;
  }

  std::vector<std::string> autoCompleteAll(const std::string &prefix)
  {
    trie *node = root;
    for (char c : prefix)
    {
      if (node->children.find(c) == node->children.end())
        return {};
      node = node->children[c];
    }
    std::vector<std::string> results;
    std::function<void(trie *, std::string)> dfs = [&](trie *n, std::string s)
    {
      if (n->isEnd)
        results.push_back(s);
      for (auto &p : n->children)
        dfs(p.second, s + p.first);
    };
    dfs(node, prefix);
    return results;
  }

  ~Trie()
  {
    std::function<void(trie *)> deleteNodes = [&](trie *node)
    {
      for (auto &pair : node->children)
        deleteNodes(pair.second);
      delete node;
    };
    deleteNodes(root);
  }
};

// ---------------------------------------------
// Global Trie and Readline Completion Functions
// ---------------------------------------------
Trie t;

char *trie_generator(const char *text, int state)
{
  static std::vector<std::string> matches;
  static size_t index;

  if (state == 0)
  { // first call
    matches = t.autoCompleteAll(text);
    index = 0;
  }

  if (index < matches.size())
  {
    return strdup(matches[index++].c_str());
  }
  return nullptr;
}

char **trie_completion(const char *text, int start, int end)
{
  rl_attempted_completion_over = 1;
  return rl_completion_matches(text, trie_generator);
}

// ---------------------------------------------
// Argument Parser
// ---------------------------------------------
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
      if (in_single)
      {
        current += '\\';
        current += c;
      }
      else if (in_double)
      {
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
    else if (std::isspace(static_cast<unsigned char>(c)) && !in_single &&
             !in_double)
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


// ---------------------------------------------
// Redirection Helpers
// ---------------------------------------------
int redis_handler(int redis_arg, std::string &fl_nm, int trunc = O_TRUNC)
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

void redis_end(int redis_arg, int saved_fd)
{
  dup2(saved_fd, redis_arg);
  close(saved_fd);
}
std::vector<std::string> findAllExecutables()
{
  std::vector<std::string> executables;
  const char *env_p = getenv("PATH");
  if (!env_p)
    return executables;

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
        std::filesystem::path filePath = entry.path();
        if (std::filesystem::exists(filePath) &&
            access(filePath.c_str(), X_OK) == 0)
        {
          executables.push_back(filePath.filename().string());
        }
      }
    }
    catch (const std::filesystem::filesystem_error &)
    {
      continue;
    }
  }
  return executables;
}
 
 
std::string findExecutableInPath(const std::string &executableName)
{
  if (executableName.find('/') != std::string::npos)
  {
    std::filesystem::path fp(executableName);
    if (std::filesystem::exists(fp) && access(fp.c_str(), X_OK) == 0)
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
int historyCommand(const std::vector<std::string> &args)
{
  if (args.empty() || args[0] != "history")
    return -1;

  int limit = 0;
  try
  {
    limit = (args.size() >= 2) ? std::stoi(args[1]) : 0;
  }
  catch(const std::exception& e)
  {
    limit = 0;
  }
  
  if(args[1]=="-r")
  {
    const char* name = args[2].c_str();
    // HIST_ENTRY **the_list = history_list(); 
    read_history(name);
    // close(flnm);
    return 0;
  }
  else if(args[1]=="-w")
  {
    const char* name = args[2].c_str();
    // HIST_ENTRY **the_list = history_list(); 
    write_history(name);
    // close(flnm);
    return 0;
  }
  else if(args[1]=="-a")
  {
    const char* name = args[2].c_str();
    // HIST_ENTRY **the_list = history_list(); 
    HIST_ENTRY **the_list = history_list();
    int total = 0;
    if (the_list) { while (the_list[total]) ++total; }
    int nelements = total - last_added_history_index;
    if (nelements > 0) {
      append_history(nelements, name);
      last_added_history_index = total;
    }
    // close(flnm);
    return 0;
  }

   int history_base = history_base;
  

  HIST_ENTRY **the_list = history_list();
  if (the_list)
  {
    if(limit ==0)
    {for (int i = 0; the_list[i]; i++)
    {
      std::cout << i+1 << "  " << the_list[i]->line << std::endl;
    }}
    else
    {
      int start = 0;
      for (int i = 0; the_list[i]; i++)
      {
        start++;
      }
      start = std::max(0, start - limit);
      for (int i = start; the_list[i]; i++)
      {
        std::cout << i+1  << "  " << the_list[i]->line << std::endl;
      }
    }
  }

  return 0;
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
  auto it = builtins.find(word);
  if (it != builtins.end())
  {
    std::cout << word << " is a shell builtin" << "\n";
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
    return -1;
  }

  std::vector<char *> argv;
  argv.reserve(args.size() + 1);
  for (const auto &s : args)
    argv.push_back(const_cast<char *>(s.c_str()));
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

int pipe_helper_runner(const std::vector<std::string> &args)
{
  
  
    auto it = builtins.find(args[0]);
    if (it != builtins.end())
    {
      int code = it->second(args);
      return code;
      
    }
    else
    {
      if (args.empty())
        return -1;

      std::string path = findExecutableInPath(args[0]);
      if (path.empty())
      {
        return -1;
      }

      std::vector<char *> argv;
      argv.reserve(args.size() + 1);
      for (const auto &s : args)
        argv.push_back(const_cast<char *>(s.c_str()));
      argv.push_back(nullptr);
      execv(path.c_str(), argv.data());
      perror("execv failed");
      _exit(1);
    }
  
  
  return 0;
}
int pipe_runner(const std::vector<std::string>& args)
{
    //--------------------------------------------------------------
    // Split tokens into individual commands
    //--------------------------------------------------------------
    std::vector<std::vector<std::string>> commands;
    std::vector<std::string> current;
    for (auto& a : args) {
        if (a == "|") {
            if (!current.empty()) commands.push_back(current);
            current.clear();
        } else {
            current.push_back(a);
        }
    }
    if (!current.empty()) commands.push_back(current);

    int n = static_cast<int>(commands.size());
    if (n == 0) return 0;

    //--------------------------------------------------------------
    // Create N‑1 pipes
    //--------------------------------------------------------------
    std::vector<int[2]> pipes(n - 1);
    for (int i = 0; i < n - 1; ++i) {
        if (pipe(pipes[i]) == -1) {
            perror("pipe");
            return -1;
        }
    }

    //--------------------------------------------------------------
    // Fork one child per command
    //--------------------------------------------------------------
    for (int i = 0; i < n; ++i) {

        pid_t pid = fork();
        if (pid == -1) {
            perror("fork");
            return -1;
        }

        if (pid == 0) {
            // ------------------ CHILD PROCESS ---------------------

            //  a) connect previous pipe -> stdin
            if (i > 0) {
                dup2(pipes[i - 1][0], STDIN_FILENO);
            }

            //  b) connect next pipe -> stdout
            if (i < n - 1) {
                dup2(pipes[i][1], STDOUT_FILENO);
            }

            //  c) close *all* pipe fds (very important)
            for (int k = 0; k < n - 1; ++k) {
                close(pipes[k][0]);
                close(pipes[k][1]);
            }

            //  d) run builtin or exec external
            pipe_helper_runner(commands[i]);

            _exit(0);
        }
        // -------------------- PARENT CONTINUES --------------------
    }

    //--------------------------------------------------------------
    // Parent closes every pipe fd it still holds
    //--------------------------------------------------------------
    for (int i = 0; i < n - 1; ++i) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }

    //--------------------------------------------------------------
    // Wait for all children
    //--------------------------------------------------------------
    for (int i = 0; i < n; ++i) wait(nullptr);

    return 0;
}
int runner(const std::vector<std::string> &args)
{
  auto it = builtins.find(args[0]);
  if (it != builtins.end())
  {
    return it->second(args);
  }
  else
  {
    return runExecutable(args);
  }
}

void historySetup()
{
  using_history();

  // Prefer HISTFILE from environment if present, otherwise fallback to HOME/.codecrafters_shell_history
  const char *env_hist = getenv("HISTFILE");
  std::string histfile;
  if (env_hist && *env_hist)
  {
    histfile = std::string(env_hist);
  }
  

  // Read previous history (ignore errors)
  read_history(histfile.c_str());

  // Initialize last_added_history_index so "history -a" only appends new entries
  HIST_ENTRY **the_list = history_list();
  int total = 0;
  if (the_list) { while (the_list[total]) ++total; }
  last_added_history_index = total;

  // Keep the histfile path alive until program exit and register writer
  static std::string *saved_histfile = nullptr;
  saved_histfile = new std::string(histfile);

  // On exit write the whole history back to the same file (preserves old + new)
  atexit([]() {
    if (saved_histfile && !saved_histfile->empty())
      write_history(saved_histfile->c_str());
  });
}

int exitShell(const std::vector<std::string> &args)
{
  int exit_code = exitFromShell(args);
  if (exit_code != -1)
  {
    exit(exit_code);
  }
  return 0;
}

int main()
{
  std::vector<std::string> executables = findAllExecutables();
  for (const auto &exe : executables)
    t.insert(exe);
  for (auto &p : builtins)
    t.insert(p.first);


  using_history();                                   
  rl_attempted_completion_function = trie_completion; // ✅ CHANGE: hook our completion

  while (1)
  {
    char *input = readline("$ "); 
    if (!input)
      break; // Ctrl+D

    if (*input)
      add_history(input);

    std::string line(input);
    free(input);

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
      if ((args[argSize - 2] == ">" || args[argSize - 2] == "1>" ||
           args[argSize - 2] == ">>" || args[argSize - 2] == "1>>"))
      {
        redis_arg = STDOUT_FILENO;
        if (args[argSize - 2] == ">>" || args[argSize - 2] == "1>>")
        {
          trunc = O_APPEND;
        }
      }
      else if (args[argSize - 2] == "2>" ||
               args[argSize - 2] == "2>>")
      {
        redis_arg = STDERR_FILENO;
        if (args[argSize - 2] == "2>>")
        {
          trunc = O_APPEND;
        }
      }
    } 

    if (redis_arg != -1)
    {
      saved_fd = redis_handler(redis_arg, args[argSize - 1], trunc);
      args.pop_back();
      args.pop_back();
    }

    if (args.empty())
      continue;
    bool pipe_found = false;
    for(const auto &arg: args)
    {
      if(arg=="|")
      {
        pipe_found = true;
        break;
      }
    }
  int code=-1;
  if(pipe_found)
  {
      code = pipe_runner(args);
  }
  else
  {
     code = runner(args);
  }

   

    if (code == -1)
    {
      std::cout << args[0] << ": command not found\n";
    }

    if (redis_arg != -1)
    {
      std::cout.flush();
      redis_end(redis_arg, saved_fd);
      std::cout.flush();
    }

    exitShell(args);
  }
  return 0;
}
