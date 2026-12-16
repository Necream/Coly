#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#endif
#include <iostream>
#include <string>
#ifndef _WIN32
// 提供 pid_t 类型定义
#include <sys/types.h>
// 提供 waitpid 函数声明
#include <sys/wait.h>
// 如果用到了 fork/exec 等函数，还需要这个头文件
#include <unistd.h>
#endif
#include "Coly.hpp"
#ifdef _WIN32
// Main function to run the Coly interpreter
// It takes command line arguments to specify the Coly file to run
int main(int argc, char *argv[]){
    std::string host = "127.0.0.1";
    std::string port = "12345";
    NetworkSession session;
    if (!connect_to_server(session, host, port)) {
        std::cout << "Failed to connect to server" << std::endl;
        return 1;
    }
    if(argc == 3){
        std::string command = "login subprocess ";
        command += argv[2];
        std::string echo = send_message(session, command);
        if(echo.substr(0, 7) == "[ERROR]") {
            std::cout << echo << std::endl;
            close_connection(session);
            return 1;
        }
        useCly(readCly(argv[1]),session);
        close_connection(session);
        return 0;
    }
    if(1){
        int retrynum=0;
        std::string echo="";
        std::string proof=GXPass::c12c2<int,std::string>(time(0));
        do{
            std::string command="reg process ";
            command+=GXPass::number2ABC(GXPass::compile(proof));
            proof=GXPass::number2ABC(GXPass::compile(proof));
            echo = send_message(session, command);
            if(echo.substr(0, 7) == "[ERROR]") retrynum++;
        }while(retrynum<5&&echo.substr(0, 7) != "[ERROR]");
        if(retrynum==5){
            std::cout << echo << std::endl;
            close_connection(session);
            return 1;
        }
    }
    // std::cout<<echo<<std::endl;
    if(argc==1){
        useCly(readCly("C:\\Coly\\InteractiveColy.cly"),session);
    }
    if(argc==2){
        useCly(readCly(argv[1]),session);
        // useCly(readCly("test.cly"),session);
    }
    close_connection(session);
    return 0;
}
#else
int main(int argc, char *argv[]){
    std::string host = "127.0.0.1";
    std::string port = "12345";
    NetworkSession session;
    if (!connect_to_server(session, host, port)) {
        std::cout << "Failed to connect to server" << std::endl;
        return 1;
    }
    if(argc == 3){
        std::string command = "login subprocess ";
        command += argv[2];
        std::string echo = send_message(session, command);
        if(echo.substr(0, 7) == "[ERROR]") {
            std::cout << echo << std::endl;
            close_connection(session);
            return 1;
        }
        useCly(readCly(argv[1]),session);
        close_connection(session);
        return 0;
    }
    if(1){
        int retrynum=0;
        std::string echo="";
        std::string proof=GXPass::c12c2<int,std::string>(time(0));
        do{
            std::string command="reg process ";
            command+=GXPass::number2ABC(GXPass::compile(proof));
            proof=GXPass::number2ABC(GXPass::compile(proof));
            echo = send_message(session, command);
            if(echo.substr(0, 7) == "[ERROR]") retrynum++;
        }while(retrynum<5&&echo.substr(0, 7) != "[ERROR]");
        if(retrynum==5){
            std::cout << echo << std::endl;
            close_connection(session);
            return 1;
        }
    }
    // std::cout<<echo<<std::endl;
    if(argc==1){
        useCly(readCly("/usr/local/share/Coly/InteractiveColy.cly"),session);
    }
    if(argc==2){
        useCly(readCly(argv[1]),session);
    }
    close_connection(session);
    return 0;
}
#endif
