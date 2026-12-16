#ifndef __COLY_HPP__
#define __COLY_HPP__

#define COLY_VERSION "3.1.5"

#include <iostream>
#include <string>
#include <cstdio>
#include <fstream>
#include <map>
#include <cstdlib>
#include <vector>
#include <regex>
#include <thread>
#include <mutex>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
#endif
#include "json.hpp"
#include "GXPass.hpp"
#include "VariableSyncService.hpp"
using JSON = nlohmann::json;
#ifdef _WIN32
#define COLYPATH "C:\\Coly\\"
#define TempPATH "C:\\Coly\\TempCode\\"
#else
#define COLYPATH "/usr/local/share/Coly/"
#define TempPATH "/usr/local/share/Coly/TempCode/"
#endif

#ifdef _WIN32
using ProcessID = int64_t;
#else
using ProcessID = pid_t;
#endif
std::vector<ProcessID> subprocesses;
std::mutex subprocess_mutex;
#ifdef _WIN32
std::vector<HANDLE> subprocessJobs;

// Escape a Windows command-line argument.
static std::string QuoteWindowsArgument(const std::string& arg)
{
    std::string result = "\"";
    size_t backslashes = 0;

    for (char c : arg)
    {
        if (c == '\\')
        {
            ++backslashes;
        }
        else if (c == '"')
        {
            result.append(backslashes * 2 + 1, '\\');
            result += '"';
            backslashes = 0;
        }
        else
        {
            result.append(backslashes, '\\');
            backslashes = 0;
            result += c;
        }
    }

    // Escape trailing backslashes before the closing quote.
    result.append(backslashes * 2, '\\');
    result += '"';

    return result;
}

#endif


void StartProcess(
    const std::string& filepath,
    const std::vector<std::string>& argv,
    std::function<void(const std::string&)> onOutput)
{
    if (filepath.empty())
        return;

#ifdef _WIN32

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE hRead = NULL;
    HANDLE hWrite = NULL;

    if (!CreatePipe(&hRead, &hWrite, &sa, 0))
        return;

    if (!SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0))
    {
        CloseHandle(hRead);
        CloseHandle(hWrite);
        return;
    }

    // Use NUL as child stdin.
    HANDLE hNull = CreateFileA(
        "NUL",
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        &sa,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL);

    if (hNull == INVALID_HANDLE_VALUE)
    {
        CloseHandle(hRead);
        CloseHandle(hWrite);
        return;
    }

    STARTUPINFOA si{};
    PROCESS_INFORMATION pi{};

    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = hNull;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;

    // Build a properly escaped command line.
    std::string cmd = QuoteWindowsArgument(filepath);

    for (const auto& a : argv)
    {
        cmd += " ";
        cmd += QuoteWindowsArgument(a);
    }

    // Pass NULL as lpApplicationName so CreateProcess parses the quoted
    // executable from lpCommandLine and searches PATH for it. A partial path
    // in lpApplicationName is resolved against the current directory only,
    // which makes bare commands such as "py" fail with ERROR_FILE_NOT_FOUND.
    BOOL ok = CreateProcessA(
        NULL,
        cmd.data(),
        NULL,
        NULL,
        TRUE,
        CREATE_NO_WINDOW,
        NULL,
        NULL,
        &si,
        &pi);

    CloseHandle(hNull);
    CloseHandle(hWrite);

    if (!ok)
    {
        std::cout << "Error: Failed to start process: " << filepath
                  << " (Win32 error " << GetLastError() << ")" << std::endl;
        CloseHandle(hRead);
        return;
    }

    // Register process and create its Job Object BEFORE
    // starting the output-reading thread.
    {
        std::lock_guard<std::mutex> lock(subprocess_mutex);

        subprocesses.push_back(pi.dwProcessId);

        HANDLE hJob = CreateJobObjectA(NULL, NULL);

        if (hJob != NULL)
        {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};

            jeli.BasicLimitInformation.LimitFlags =
                JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

            BOOL configured = SetInformationJobObject(
                hJob,
                JobObjectExtendedLimitInformation,
                &jeli,
                sizeof(jeli));

            BOOL assigned = FALSE;

            if (configured)
            {
                assigned = AssignProcessToJobObject(
                    hJob,
                    pi.hProcess);
            }

            if (assigned)
            {
                subprocessJobs.push_back(hJob);
            }
            else
            {
                CloseHandle(hJob);
            }
        }
    }

    std::thread([hRead, pi, onOutput]() {

        char buffer[4096];

        while (true)
        {
            DWORD bytesAvailable = 0;

            if (!PeekNamedPipe(
                hRead,
                NULL,
                0,
                NULL,
                &bytesAvailable,
                NULL))
            {
                // Broken pipe / EOF / read error.
                break;
            }

            if (bytesAvailable == 0)
            {
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(10));

                continue;
            }

            DWORD bytesRead = 0;

            DWORD toRead = (bytesAvailable < sizeof(buffer))
                ? bytesAvailable
                : static_cast<DWORD>(sizeof(buffer));

            if (!ReadFile(
                hRead,
                buffer,
                toRead,
                &bytesRead,
                NULL))
            {
                break;
            }

            if (bytesRead == 0)
                break;

            if (onOutput)
            {
                try
                {
                    onOutput(std::string(buffer, bytesRead));
                }
                catch (...)
                {
                    // Prevent user callback exceptions from
                    // terminating the detached thread.
                }
            }
        }

        CloseHandle(hRead);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);

    }).detach();


#else

    int pipefd[2];

    if (pipe(pipefd) == -1)
        return;

    pid_t pid = fork();

    if (pid < 0)
    {
        close(pipefd[0]);
        close(pipefd[1]);
        return;
    }

    if (pid == 0)
    {
        // Child process.

        if (setpgid(0, 0) == -1)
            _exit(1);

        if (dup2(pipefd[1], STDOUT_FILENO) == -1)
            _exit(1);

        if (dup2(pipefd[1], STDERR_FILENO) == -1)
            _exit(1);

        close(pipefd[0]);
        close(pipefd[1]);

        std::vector<char*> args;

        args.push_back(const_cast<char*>(filepath.c_str()));

        for (const auto& a : argv)
        {
            args.push_back(const_cast<char*>(a.c_str()));
        }

        args.push_back(nullptr);

        execvp(filepath.c_str(), args.data());

        _exit(127);
    }

    // Parent process.

    close(pipefd[1]);

    int flags = fcntl(pipefd[0], F_GETFL, 0);

    if (flags == -1 ||
        fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK) == -1)
    {
        close(pipefd[0]);

        kill(-pid, SIGKILL);

        while (waitpid(pid, nullptr, 0) == -1 && errno == EINTR)
        {
        }

        return;
    }

    {
        std::lock_guard<std::mutex> lock(subprocess_mutex);
        subprocesses.push_back(pid);
    }

    std::thread([fd = pipefd[0], pid, onOutput]() {

        char buffer[4096];

        bool pipeEOF = false;
        bool processExited = false;

        while (!pipeEOF || !processExited)
        {
            struct pollfd pfd{};

            pfd.fd = fd;
            pfd.events = POLLIN | POLLHUP;

            int ret = poll(&pfd, 1, 50);

            if (ret == -1)
            {
                if (errno == EINTR)
                    continue;

                break;
            }

            if (ret > 0 &&
                (pfd.revents & (POLLIN | POLLHUP | POLLERR)))
            {
                // Drain all currently available data.
                while (true)
                {
                    ssize_t count = read(fd, buffer, sizeof(buffer));

                    if (count > 0)
                    {
                        if (onOutput)
                        {
                            try
                            {
                                onOutput(std::string(
                                    buffer,
                                    static_cast<size_t>(count)));
                            }
                            catch (...)
                            {
                                // Ignore callback exceptions.
                            }
                        }

                        continue;
                    }

                    if (count == 0)
                    {
                        pipeEOF = true;
                        break;
                    }

                    if (errno == EINTR)
                        continue;

                    if (errno == EAGAIN || errno == EWOULDBLOCK)
                        break;

                    pipeEOF = true;
                    break;
                }
            }

            // Reap child process without blocking.
            if (!processExited)
            {
                int status = 0;

                pid_t result = waitpid(pid, &status, WNOHANG);

                if (result == pid)
                {
                    processExited = true;
                }
                else if (result == -1)
                {
                    if (errno != EINTR)
                        processExited = true;
                }
            }

            // If the child exited but the pipe still has data,
            // continue polling and draining until EOF.
        }

        close(fd);

        // Ensure the child is reaped.
        if (!processExited)
        {
            while (waitpid(pid, nullptr, 0) == -1 &&
                errno == EINTR)
            {
            }
        }

    }).detach();

#endif
}

void RunCommand(const std::string& command)
{
    std::vector<std::string> args;
    std::string filepath;

    // 使用正则支持双引号带空格的参数
    std::regex re(R"((\"[^\"]+\"|\S+))");
    auto words_begin = std::sregex_iterator(command.begin(), command.end(), re);
    auto words_end   = std::sregex_iterator();

    bool first = true;
    for (std::sregex_iterator i = words_begin; i != words_end; ++i) {
        std::string token = (*i).str();
        // 去掉双引号
        if (!token.empty() && token.front() == '"' && token.back() == '"')
            token = token.substr(1, token.size() - 2);

        if (first) {
            filepath = token; // 第一个是可执行文件
            first = false;
        } else {
            args.push_back(token); // 后续是参数
        }
    }

    StartProcess(filepath, args, [](const std::string& output){
        std::cout << output;
    });
}


// Map to store the line number of defined variables, codes and positions
// This is used to check if a variable or code is defined before use
std::map<std::string, int> definedline;
// Get the prefix of a std::string with a specified length
std::string prefix(std::string str,int len){
    if(str.length() < len) return str;
    return str.substr(0, len);
}
// The following operations are supported in Coly
// define: define a variable or code or position
// use: use a  code
// jump: jump to a code / position
// import lib: import a libary
// print: print a variable or code
// printwithoutanewline: print a variable or code without a newline
// do: execute a code
// exit: exit the program
// ifn: if not, execute a code
// if: if, execute a code
std::vector<std::string> operationlist = {
    "define",
    "usewithoutwait",
    "use",
    "jump",
    "printwithoutanewline",
    "print",
    "do",
    "exit",
    "ifn",
    "if",
    "import lib",
    "commitvaroperation",
    "killallsubprocess"
};
std::vector<std::string> skipsynclist = {
    "Input",
    "InputLine",
    "NoReg",
    "Size",
    "ASCII",
    "ColyVersion"
};
// Structure to hold information about defined variables, codes, and positions
// It includes type, name, language, content, code information, and variable type
struct defineinfo {
    std::string name; // name of the variable/code/positon
    std::string language; // language type, e.g., C++, Python, etc.
    std::string content; // content of the variable or code
    std::vector<std::string> functioncontent; // for function, store the content of the function
    bool isprivate; // whether the variable or code is private
    defineinfo(){
        name = "";
        language = "";
        content = "";
        isprivate = false;
    }
    friend std::ostream& operator<<(std::ostream &os, const defineinfo &info) {
        os  << "Name: "     << info.name     << std::endl
        << "Language: " << info.language << std::endl
        << "Content: "  << info.content  << std::endl;
        return os;
    }
    std::string getvalue(NetworkSession& session){
        std::string commit_command="get var ";
        commit_command+=this->name;
        std::string echo="";
        if(!isprivate) echo=send_message(session,commit_command);
        if(prefix(echo, 7) == "[ERROR]" && !isprivate){
            std::cout << echo << std::endl;
            return echo;
        }
        JSON j;
        if(!isprivate) j=JSON::parse(echo);
        if(!isprivate) this->content=j["Value"];
        std::string content = this->content;
        if(name == "InputLine"){
            std::getline(std::cin >> std::ws, content);
        }else if(name == "Input"){
            std::string temp;
            std::cin>> content;
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        }else if(name == "Size"){
            return std::to_string(content.size());
        }else if(name == "ASCII"){
            return GXPass::c12c2<char,std::string>((char)(GXPass::c12c2<std::string,int>(content)));
        }else if(name == "ColyVersion"){
            return COLY_VERSION;
        }
        return content;
    }
};
// Map to store defined positions
std::map<std::string, int> definedposition;
// Map to store defined variables
std::map<std::string, defineinfo> definedvar;
// Map to store compiled codes
std::map<std::string, bool> compiledcode;
// Map to store defined codes
std::map<std::string, defineinfo> definedfunction;
std::string GetVarValue(std::string varname, NetworkSession& session){
    if(definedvar.find(varname) != definedvar.end()){
        return definedvar[varname].getvalue(session);
    } else {
        std::string command="get var "+varname;
        std::string echo = send_message(session, command);
        if(prefix(echo,7)=="[ERROR]"){
            std::cout<<echo<<std::endl;
            return echo;
        }
        JSON j = JSON::parse(echo);
        return j["Value"];
    }
}
std::string getSyntaxValue(const std::string &content, NetworkSession& session){
    std::stringstream ret;
    for(int i=0;i<content.size();i++){
        char c = content[i];
        if(c == '$'){
            std::string varname;
            for(i=i+1;i<content.size();i++){
                if(content[i] == ' ' || content[i] == '\n' || content[i] == '\r'){
                    break;
                }
                varname += content[i];
            }
            ret << GetVarValue(varname, session);
        }else if(c == '\n'){
            ret << std::endl;
        }else if(c == '\r'){
            // Ignore carriage return
        }else ret << c;
    }
    return ret.str();
}
// Judge the type of a define operation, register the variable or code and return the defineinfo
defineinfo judgedefine(std::string content, NetworkSession& session, bool &defining, int lineid, bool &overdefine){
    //0: type 1: named 2: with 3: codeinfo/varinfo 4:vartype 5:| 6: codevar
    defineinfo info;
    int infotype = 0;
    std::string varname="";
    std::string type="";
    std::string left="";
    std::string functionname="";
    defining = true;
    // Avoid replacing var/privatevar content
    // while(content.find("  ") != std::string::npos) content.replace(content.find("  "), 2, " ");
    for(char c : content){
        if(c == ' '){
            infotype++;
            if(infotype >= 5&&(type == "var"||type == "privatevar")){
                left += c;
            }
            if(infotype == 1&&type == "function"){
                if(!info.functioncontent.empty()) info.functioncontent.clear();
            }
            if(infotype >= 5&&type == "function"){
                if(infotype >= 6) left = "define var named "+left+" with ";
                else info.functioncontent.push_back(left);
                left="";
            }
            continue;
        }
        if(infotype == 0){// type
            type += c;
        } else if(infotype == 1){// named
        } else if(infotype == 2){// name
            info.name += c;
        } else if(infotype == 3){// with
            info.content = "";
        } else if(infotype == 4&&(type == "code"||type == "privatecode")){// Language
            info.language += c;
        } else if(infotype >= 4&&(type == "var"||type == "privatevar")){// var value
            left+=c;
        }else if(infotype >= 4&&(type == "function")){// function content
            left+=c;
        }
        else if(infotype ==5 && type == "code"){// |
        }else if(infotype==6 && type == "code"){
            left+=c;
        }
    }
    if(infotype >= 4&&type == "function"){
        if(infotype >= 5) left = "define var named "+left+" with ";
        info.functioncontent.push_back(left);
        left="";
    }
    if(type == "function") info.isprivate = true;
    if(type == "privatevar" || type == "privatecode") info.isprivate = true;
    for(std::string str:skipsynclist) if(str==info.name) info.isprivate = true;
    if(infotype==6 && type == "code"){
        getSyntaxValue(left, session);
        info.content = left;
        defining = false;
    }else if(infotype >= 2&&type == "position"){
        definedposition[info.name] = lineid;
        definedline[info.name] = lineid;
        defining = false;
        overdefine=0;
        return defineinfo();
    }else if(infotype >=4&&type == "function"){
        definedfunction[info.name] = info;
        defining = false;
        // TODO:
    }
    if(!left.empty()){
        std::string value = getSyntaxValue(left, session);
        info.content = value;
        overdefine=1;
        defining = false;
    }
    // std::co<<info<<std::endl;
    return info;
}
// Get the file extension for a given language from LanguageMap.json
std::string getextension(const std::string language, NetworkSession& session) {
    std::string LanguageVarName = language + ":extension";
    if(definedvar.find(LanguageVarName) != definedvar.end()){
        return definedvar[LanguageVarName].getvalue(session);
    }
    std::string LanguageJSONPath = COLYPATH;
    LanguageJSONPath+="Settings/LanguageMap.json";
    FILE *stream=fopen(LanguageJSONPath.c_str(), "r");
    if (!stream) {
        std::cout << "Error: Cannot open LanguageMap.json" << std::endl;
        return ".txt"; // Default extension if file cannot be opened
    }
    int c=0;
    std::string fileinfo;
    while((c=fgetc(stream))!=-1){
        fileinfo += (char)c;
    }
    fclose(stream);
    nlohmann::json json;
    try {
        json = nlohmann::json::parse(fileinfo);
    } catch (const nlohmann::json::parse_error& e) {
        std::cout << "Error: JSON parse error: " << e.what() << std::endl;
        return ".txt"; // Default extension if parsing fails
    }
    return json[language]["extension"].get<std::string>();
}
// Get the need of compile for a given language from LanguageMap.json
bool getneedcompile(const std::string language, NetworkSession& session) {
    std::string LanguageVarName = language + ":needcompile";
    if(definedvar.find(LanguageVarName) != definedvar.end()){
        std::string value = definedvar[LanguageVarName].getvalue(session);
        return value == "true" || value == "1";
    }
    std::string LanguageJSONPath = COLYPATH;
    LanguageJSONPath+="Settings/LanguageMap.json";
    FILE *stream=fopen(LanguageJSONPath.c_str(), "r");
    if (!stream) {
        std::cout << "Error: Cannot open LanguageMap.json" << std::endl;
        return false; // Default if file cannot be opened
    }
    int c=0;
    std::string fileinfo;
    while((c=fgetc(stream))!=-1){
        fileinfo += (char)c;
    }
    fclose(stream);
    nlohmann::json json;
    try {
        json = nlohmann::json::parse(fileinfo);
    } catch (const nlohmann::json::parse_error& e) {
        std::cout << "Error: JSON parse error: " << e.what() << std::endl;
        return false; // Default if parsing fails
    }
    return json[language]["needcompile"].get<bool>();
}
// Get the compiler run command for a given language from LanguageMap.json
std::string getcompilerun(const std::string language, NetworkSession& session) {
    std::string LanguageVarName = language + ":compilerun";
    if(definedvar.find(LanguageVarName) != definedvar.end()){
        return definedvar[LanguageVarName].getvalue(session);
    }
    std::string LanguageJSONPath = COLYPATH;
    LanguageJSONPath+="Settings/LanguageMap.json";
    FILE *stream=fopen(LanguageJSONPath.c_str(), "r");
    if (!stream) {
        std::cout << "Error: Cannot open LanguageMap.json" << std::endl;
        return ".txt"; // Default run if file cannot be opened
    }
    int c=0;
    std::string fileinfo;
    while((c=fgetc(stream))!=-1) fileinfo += (char)c;
    fclose(stream);
    nlohmann::json json;
    try {
        json = nlohmann::json::parse(fileinfo);
    } catch (const nlohmann::json::parse_error& e) {
        std::cout << "Error: JSON parse error: " << e.what() << std::endl;
        return ""; // Default run if parsing fails
    }
    return json[language]["compilerun"].get<std::string>();
}
// Get the run command for a given language from LanguageMap.json
std::string getrun(const std::string language, NetworkSession& session) {
    std::string LanguageVarName = language + ":run";
    if(definedvar.find(LanguageVarName) != definedvar.end()){
        return definedvar[LanguageVarName].getvalue(session);
    }
    // std::co << "Getting run command for language: " << language << std::endl;
    std::string LanguageJSONPath = COLYPATH;
    LanguageJSONPath+="Settings/LanguageMap.json";
    FILE *stream=fopen(LanguageJSONPath.c_str(), "r");
    if (!stream) {
        std::cout << "Error: Cannot open LanguageMap.json" << std::endl;
        return ".txt"; // Default run if file cannot be opened
    }
    int c=0;
    std::string fileinfo;
    while((c=fgetc(stream))!=-1){
        fileinfo += (char)c;
    }
    fclose(stream);
    nlohmann::json json;
    try {
        json = nlohmann::json::parse(fileinfo);
    } catch (const nlohmann::json::parse_error& e) {
        std::cout << "Error: JSON parse error: " << e.what() << std::endl;
        return ""; // Default run if parsing fails
    }
    return json[language]["run"].get<std::string>();
}
// Use a defined code, compile it if necessary, and run it
void usedefine(const std::string &content, NetworkSession& session, bool wait=true) {
    if(definedline.find(content) == definedline.end()){
        std::cout << "Error: Undefined variable or code: " << content << std::endl;
        return;
    }
    defineinfo info = definedvar[content];
    std::string extension = getextension(info.language, session);
    std::string filename = TempPATH;
    filename += GXPass::number2ABC(GXPass::compile(info.name))+"."+extension;
    FILE *fp = fopen(filename.c_str(), "wb");
    if (!fp) {
        std::cout << "Error: Cannot open file " << filename << std::endl;
        return;
    }
    for(char c:info.content) fputc(c, fp);
    fclose(fp);
    std::string command = "";
    std::string codename = GXPass::number2ABC(GXPass::compile(info.name));
    if((compiledcode.find(codename) != compiledcode.end() && compiledcode[codename]) || !getneedcompile(info.language, session)){
        command=getrun(info.language, session); // If the code has been compiled, just run it
    } else command=getcompilerun(info.language, session); // If the code has not been compiled, compile it first
    size_t pos = command.find('$');
    while(pos != std::string::npos)command.replace(pos, 1, filename),pos = command.find('$');
    pos = command.find('^');
    std::string outputfilepath = filename.substr(0, filename.find_last_of('.'));
    while(pos != std::string::npos) command.replace(pos, 1, outputfilepath),pos = command.find('^');
    pos = command.find('*');
    static int num=0;
    std::string sessiondata(reinterpret_cast<const char*>(&session),sizeof(session));
    static std::string RunProof=GXPass::c12c2<int,std::string>(time(0));
    if((definedvar.find("NoReg") != definedvar.end())&&(definedvar["NoReg"].getvalue(session) != "true")||definedvar.find("NoReg")==definedvar.end()) RunProof = GXPass::number2ABC(GXPass::compile(GXPass::compile(RunProof)+"_"+GXPass::c12c2<int,std::string>(num++)+"_"+GXPass::compile(sessiondata)));
    else RunProof = "";
    while(pos != std::string::npos) command.replace(pos, 1, RunProof),pos = command.find('*');
    std::string regcommand = "reg subprocess ";
    regcommand += RunProof;
    std::string echo;
    if((definedvar.find("NoReg") != definedvar.end())&&(definedvar["NoReg"].getvalue(session) != "true")||definedvar.find("NoReg")==definedvar.end()){
        echo = send_message(session, regcommand);
    }
    if(prefix(echo, 7) == "[ERROR]"){
        std::cout << echo << std::endl;
        return;
    }
    if(command.empty()){
        std::cout << "Error: No run command defined for language: " << info.language << std::endl;
        return;
    }
    // std::cout<< "Running command: " << command << std::endl;
    if(wait) system(command.c_str());
    else{
        if((compiledcode.find(codename) != compiledcode.end() && compiledcode[codename]) || !getneedcompile(info.language, session)){
            RunCommand(command);
        }else{
            std::cout<<"Jumped \'usewithoutdefine\' because ";
            if(compiledcode.find(codename) == compiledcode.end() || !compiledcode[codename]) std::cout<<"the code has not been compiled yet"<<std::endl;
            else if(getneedcompile(info.language, session)) std::cout<<"the code needs to be compiled"<<std::endl;
            else std::cout<<"unknown reason"<<std::endl;
        }
    }
    compiledcode[codename] = true; // Mark the code as compiled
}
// Print the content to the console, handling variables and newlines
// This function replaces variables with their values and prints the content to the console
void print(const std::string &content, NetworkSession& session) {
    std::cout<< getSyntaxValue(content, session)<<std::flush;
}
std::string definevarcommand(const defineinfo &info, NetworkSession& session){
    if(info.isprivate == true) return "";
    std::string command;
    JSON j = {
        {"Name", info.name},
        {"Value", info.content},
        {"Timestamp", time(0)}
    };
    command = "sync var " + j.dump();
    // std::co<<command<<std::endl;
    return command;
}
std::vector<std::string> readCly(std::string path);
void useCly(std::vector<std::string> lines,NetworkSession& session);
void doCly(std::string content, int *lineid, NetworkSession& session);
// Address a line of code, handling different operations like define, use, jump, import, print, etc.
// This function processes a line of code and performs the corresponding operation
void addressline(const std::string &lineContent,int *lineid, NetworkSession& session){
    std::string line = "";
    for(char c:lineContent){
        if( c != '\t'&&
            c != '\r'&&
            c != '\n') line += c;
    }
    while(line[0] == ' ') line = line.substr(1);
    /* Process function */
    int firstspace=0;
    while(firstspace<line.size()&&line[firstspace]!=' ') firstspace++;
    if(firstspace<=line.size()){
        std::string firstword = line.substr(0, firstspace);
        if(definedfunction.find(firstword) != definedfunction.end()){
            defineinfo info = definedfunction[firstword];
            std::string content = "";
            std::vector<std::string> args;
            for(int i=firstspace+1;i<line.size();i++){
                if(line[i] == ' '){
                    args.push_back(content);
                    content = "";
                    continue;
                }
                content += line[i];
            }
            if(!content.empty()) args.push_back(content),content="";
            if(args.size() + 1 < info.functioncontent.size()) return;
            for(int i=1;i<info.functioncontent.size();i++){
                std::string content = info.functioncontent[i];
                content+=args[i-1];
                addressline(content, lineid, session);
            }
            content = info.functioncontent[0];
            content="use "+content;
            addressline(content, lineid, session);
            return;
        }
    }
    /* End of process function */
    static bool defining = false;
    bool overdefine=0;
    static defineinfo info;
    bool definedoperation=0;
    std::string commit_command="";
    std::string content = line;
    if(defining && content[0] == '|'){
        content = content.substr(1);
        // std::co<<content<<" | "<<info.codeinfo<<std::endl;
        info.content += content + "\n";
        return;
    }else if(defining && content[0] != '|'){
        defining = false;
        overdefine = 1;
        definedvar[info.name] = info;
    }
    for(int i=0;i<operationlist.size();i++){
        if(prefix(line, operationlist[i].length()) == operationlist[i]){
            std::string content = line.substr(operationlist[i].length());
            while(content[0] == ' ') content = content.substr(1);
            if(operationlist[i] == "define"){
                definedoperation=1;
                // std::co << "Defining: " << content << std::endl;
                info=judgedefine(content, session,defining,*lineid,overdefine);
                // std::co<<info<<std::endl;
                if(!info.name.empty()) definedvar[info.name] = info;
                // if(!command.empty()){
                //     std::string echo=send_message(session, command);
                //     std::cout<<echo<<std::endl;
                //     if(echo.substr(0,sizeof("[ERROR]"))=="[ERROR]"){
                //         std::cout<<echo<<std::endl;
                //     }
                // }
                if(!info.name.empty()) definedline[info.name] = *lineid;
                break;
            } else if(operationlist[i] == "usewithoutwait"){
                definedoperation=1;
                // std::co << "Using: " << content << std::endl;
                // std::co<< info <<std::endl;
                usedefine(content, session, false);
                break;
            } else if(operationlist[i] == "use"){
                definedoperation=1;
                // std::co << "Using: " << content << std::endl;
                // std::co<< info <<std::endl;
                usedefine(content, session);
                break;
            } else if(operationlist[i] == "jump"){
                definedoperation=1;
                // std::co << "Jumping to: " << content << std::endl;
                // std::co<< info <<std::endl;
                *lineid = definedline[content];
                if(definedposition.find(content) == definedposition.end()) usedefine(content, session);
                break;
            } else if(operationlist[i] == "printwithoutanewline"){
                definedoperation=1;
                print(content, session);
                break;
            } else if(operationlist[i] == "print"){
                definedoperation=1;
                print(content + " \n", session);
                break;
            }else if (operationlist[i] == "do") {
                definedoperation=1;
                int *fake_lineid = new int(-1);
                doCly(content, fake_lineid, session);
                delete fake_lineid;
                break;
            } else if (operationlist[i] == "exit") {
                definedoperation=1;
                exit(0);
            } else if(operationlist[i] == "if") {
                definedoperation=1;
                // std::co << "If: " << content << std::endl;
                int varnum=0;
                std::string var1,var2;
                std::string varname;
                std::string left="";
                for(int i=0;i<content.size();i++){
                    char c = content[i];
                    if(c=='$'){
                        varnum++;
                    } else if(c==' '){
                        if(varnum == 1) {
                            var1=GetVarValue(varname, session);
                        } else if (varnum == 2) {
                            var2=GetVarValue(varname, session);
                            i++;
                            for(;i<content.size();i++){
                                left+=content[i];
                            }
                            break;
                        }
                        varname="";
                    } else varname+=c;
                    // else break;
                }

                // std::cout<<"var1: "<<var1<<" var2: "<<var2<<" left: "<<left<<std::endl;
                if(var1==var2) doCly(left, lineid, session);
                break;
            } else if(operationlist[i] == "ifn") {
                definedoperation=1;
                // std::co << "If: " << content << std::endl;
                int varnum=0;
                std::string var1,var2;
                std::string varname;
                std::string left="";
                for(int i=0;i<content.size();i++){
                    char c = content[i];
                    if(c=='$'){
                        varnum++;
                    } else if(c==' '){
                        if(varnum == 1) {
                            var1=GetVarValue(varname, session);
                        } else if (varnum == 2) {
                            var2=GetVarValue(varname, session);
                            i++;
                            for(;i<content.size();i++){
                                left+=content[i];
                            }
                            break;
                        }
                        varname="";
                    } else varname+=c;
                    // else break;
                }

                // std::cout<<"var1: "<<var1<<" var2: "<<var2<<" left: "<<left<<std::endl;
                if(var1!=var2) doCly(left, lineid, session);
                break;
            } else if(operationlist[i] == "import lib"){
                definedoperation=1;
                useCly(readCly(content), session);
                break;
            } else if(operationlist[i] == "commitvaroperation"){
                definedoperation=1;
                std::string echo = send_message(session, content);
                if(prefix(echo, 7) == "[ERROR]"){
                    std::cout << echo << std::endl;
                    return;
                }
                break;
            } else if(operationlist[i] == "killallsubprocess"){
                definedoperation=1;
                {
                    std::lock_guard<std::mutex> lock(subprocess_mutex);
#ifdef _WIN32
                    for (HANDLE hJob : subprocessJobs) {
                        if (hJob != NULL) {
                            TerminateJobObject(hJob, 1);
                            CloseHandle(hJob);
                        }
                    }
                    subprocessJobs.clear();
                    for (ProcessID pid : subprocesses) {
                        HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, (DWORD)pid);
                        if (hProcess != NULL) {
                            TerminateProcess(hProcess, 0);
                            CloseHandle(hProcess);
                        }
                    }
#else
                    for (ProcessID pid : subprocesses) {
                        kill(-pid, SIGKILL);
                        kill(pid, SIGKILL);
                    }
#endif
                    subprocesses.clear();
                }
                break;
            }
        }
    }
    if(!definedoperation) std::cout<<"Unknown Command:"<<line<<std::endl;
    if(overdefine){
        commit_command=definevarcommand(info, session);
        if(!commit_command.empty()){
            std::string echo=send_message(session, commit_command);
            // std::co<<echo<<std::endl;
            if(prefix(echo, 7) == "[ERROR]"){
                std::cout<<echo<<std::endl;
            }
        }
        overdefine=0;
    }
}
void doCly(std::string content, int *lineid, NetworkSession& session){
    std::string command = getSyntaxValue(content, session);
    addressline(command, lineid, session);
}
// Read a Coly file and return its lines, handling imports
std::vector<std::string> readCly(std::string path){
    std::ifstream stream(path);
    if(!stream.is_open()){
        return {"Error: Cannot open file " + path};
    }
    std::vector<std::string> lines;
    std::string line;
    while(getline(stream, line)){
        if(prefix(line, sizeof("import lib")) == "import lib "){
            std::string importpath = line.substr(sizeof("import lib ")-1);
            // std::co<< "Importing library: " << importpath << std::endl;
            bool isabs = false;
            std::string temp = "";
            for(auto c:importpath) if(c!='\r'&&c!='\n') temp+=c;
            importpath = temp;
            for(char c:importpath) if(c == ':'){isabs=true;break;}
            if(importpath[0] == '/') isabs=true;
            if(importpath.find("../") != std::string::npos || importpath.find("./") != std::string::npos) isabs=true;
            if(importpath.find("..\\") != std::string::npos || importpath.find(".\\") != std::string::npos) isabs=true;
            std::string libpath=importpath;
            if(!isabs){
                libpath = COLYPATH;
                libpath += "lib/";
                libpath += importpath;
            }
            std::vector<std::string> importinfo=readCly(libpath);
            for(std::string importline : importinfo){
                lines.push_back(importline);
            }
            continue;
        }
        lines.push_back(line);
    }
    stream.close();
    // for(std::string line:lines) std::cout<<line<<std::endl;
    return lines;
}
// Use a Coly file, processing its lines and handling jumps
void useCly(std::vector<std::string> lines,NetworkSession& session){
    for(int lineid=0;lineid<lines.size();lineid++){
        std::string line = lines[lineid];
        if(line.empty() || line[0] == '#') continue; // Skip empty lines and comments
        int beforelineid = lineid;
        addressline(line, &lineid, session);
        if(beforelineid != lineid) {
            lineid--; // Adjust lineid if it was changed by a jump
        }
    }
}

#endif // __COLY_HPP__

