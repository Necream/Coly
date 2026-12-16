# Coly v3.1.5

This document was edited in **English**.
Translated by **DeepSeek V4.1 Flash 1214**

---

## Updated Content

- Changed the contents of transmitted data packets, which is incompatible with 2.x.x versions.
- Added an explanation printed when `usewithoutwait` skips execution due to unmet runtime conditions.
- Fixed the path issue when Coly reads code and uses `import lib`, and fixed absolute path support on multiple platforms.
- Fixed an issue where the `NoReg` flag was ineffective.
- Fixed an issue where `usewithoutwait` mistakenly treated everything as executable.
- Fixed an issue on Windows where `usewithoutwait` could not start code blocks using bare command names (such as Python's `py`), and added output of the Win32 error code when startup fails.
- Fixed an issue where Coly could encounter duplicate `processID` conflicts during rapid launches, preventing startup.

## Installation and Usage

Please use the installation script whenever possible; if you need to install manually, follow the directory structure and steps used by the script.
For all supported systems, you need to install the `ColyPythonSync` library.
Run `pip install .` in the `./LanguageSyncLib/ColyPythonSync/` folder of this project.

`install.sh` installs the Linux version under `/usr/local` and creates the following directories:
- **/usr/local/**
  - **bin/**
    - **coly**
  - **libexec/**
    - **coly/**
      - **ColyServer**
  - **include/**
    - **coly/**
      - **json.hpp**
      - **GXPass.hpp**
      - **VariableSyncService.hpp**
      - **NCint.hpp**
      - **asio.hpp**
      - **asio/**
      - **Coly.hpp**
      - **libVarContainer.hpp**
      - **ColyCppSync.hpp**
      - **LanguageSyncLib/**
        - **ColyCppSync.hpp**
        - **VariableSyncService.hpp**
        - **GXPass.hpp**
        - **json.hpp**
  - **share/**
    - **Coly/**
      - **InteractiveColy.cly**
      - **LanguageMap.json (manually copy LanguageMap_Linux.json)**
      - **TempCode/**

The script also:
- Compiles `Coly.cpp` and `server.cpp` with `g++ -std=c++20 -pthread`
- Copies `coly` to `/usr/local/bin/`
- Copies `ColyServer` to `/usr/local/libexec/coly/`
- Copies the configuration files to `/usr/local/share/Coly/`
- Automatically runs `pip3 install` if `ColyPythonSync/pyproject.toml` is detected
- Creates and enables `coly.service` if `systemctl` is available; otherwise it temporarily starts `ColyServer`
- Appends `/usr/local/bin` to the current user's `~/.bashrc`

In addition, you need to create the `/usr/local/share/Coly/TempCode` folder and run:
```Bash
sudo chmod 777 /usr/local/share/Coly -R
sudo chown nobody:nogroup /usr/local/share/Coly -R
```

You need to create the following folders under `C:\` on Windows as described below:
- **C:\\**
  - **Coly\\**
    - **Settings\\**
      - **LanguageMap.json (manually copy LanguageMap_Windows.json)**
    - **TempCode\\**
    - **InteractiveColy.cly (optional; if you do not copy this file, errors will occur and Coly will fail to start when launched without command-line arguments)**
    - **VariableSyncService\\**
      - **ColyServer.exe**
    - **VariableSyncLib\\ (stores the libraries needed when writing C++ code blocks, using the standard ColyVariableSyncService interface; include "ColyCppSync.hpp" when using it)**
      - **json.hpp**
      - **GXPass.hpp**
      - **ColyCppSync.hpp**
      - **NCInt.hpp**
      - **VariableSyncService.hpp**
      - **asio.hpp**
      - **asio\\**

Please note that **Coly** uses the **MSVC** compiler toolchain, so `LanguageMap_Windows.json` uses `cl.exe`. If you need to use `g++`, you must change the command manually.
If you need to use the MSVC compiler toolchain, you need to configure the following environment variables. **Please adjust the paths to match your actual installation.**
- System variable `INCLUDE`: `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.51.36231\include;C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\cppwinrt;C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared;C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\ucrt;C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um;C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\winrt;`
- System variable `LIB`: `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.51.36231\lib;C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.51.36231\lib\onecore\x64;C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64;C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\ucrt\x64;C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.51.36231\lib\x64;`
- User variable `Path`: `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.51.36231\bin\Hostx64\x64`

Please note that `ColyVariableSyncService` does **not** encrypt your data. If you need data protection, please modify the code to remove all output; this will not affect **Client** functionality.

## Changelog

- 2.4.2
Added the `ColyVersion` functional variable, which contains the current Coly version.
Fixed an issue where `print` did not flush its output, causing child process output to be lost.
Fixed the issue of disorganized subprocess management and resolved the memory and process risks of `usewithoutwait`.

- 2.3.2
Fixed an issue where `sync` would not trigger `wait` to exit.

- 2.3.1
Fixed a parsing error for the `wait` command in `server`.

- 2.3.0
Added the `killallsubprocess` feature, which will be introduced below.

- 2.2.1
Fixed the Linux installation script.

- 2.2.0
Fixed an issue where the server would accidentally delete connection credentials.

- 2.0.4
Fixed an issue where a code block might fail to register during registration.
Added missing environment variables to the documentation.

- 2.0.3
Changed the address used by the C++ code block library to connect to `ColyServer` from `localhost` to `127.0.0.1`, reducing latency by about 2 seconds.
Added exception handling to the C++ code block library. You no longer need to `define var named OnlyCompile with false` before calling C++ code blocks.
Changed the default Windows compilation command. You can now directly `#include <ColyCppSync.hpp>`.

- 2.0.1
Fixed an issue where Python could not exit under the `OnlyCompile` flag and instead returned a connection failure signal.

- 2.0.0
Updated Python language auto-sync support.
Fixed the issue where the Python module was inconvenient to load. You can now load it using the method described below.

- 1.9.3:
This update fixes the issue where trailing spaces in `define var/privatevar` variable content would disappear, but the command validation rules are now stricter. However, code written according to the documentation will work without problems.
This update adds the `[Language]:` series of variables, which support synchronization. Specific usage will be described later.
This update adds two functional variables, `Size` and `ASCII`, which cannot be synchronized. Specific usage will be described later.
This update fixes an issue where Coly could create the same `subprocessID` within the same millisecond when creating subprocesses, preventing child processes from starting.

- 1.5.3:
In this update, we fixed an issue where `Input` and `InputLine` could become unusable on Linux because `'\r'` and `'\n'` were not handled properly.
In this update, we added `privatevar` and `privatecode`, which are not synchronized to the **Server** and can significantly improve performance when synchronization is not needed.
We added the `OnlyCompile` and `NoReg` variables. `NoReg` is not synchronized to `ColyVariableSyncService`.
**Please note that if you set `NoReg = true`, then `OnlyCompile` will also not take effect, because the `OnlyCompile` flag is passed through VariableSyncService.**

- v1.3.2:
- In this update we fixed the runtime bug in `if`, changed the `if` evaluation logic, and improved the overall experience. Added the `OnlyCompile` and `NoReg` functional variables (the previous version had `OnlyCompile`, but it was not documented).

## Coly Language

**Please note: v0.3.0 and some subsequent updates require you to manually start the Server before running Coly, otherwise Coly will assume that the variable server does not exist and will not run.**

Coly is a **simple and easy-to-learn** programming language that supports referencing other programming languages within a single code block to make it easier for beginners, allowing you to fully leverage the strengths of each language to **reduce code volume**.
Coly uses linguistic logic rather than mathematical logic, which makes code more readable. However, the **drawback is that writing code becomes less straightforward**.
**Coly will be updated over the long term**, and each update will guarantee **a certain level of** compatibility.
Coly can **synchronize variables** between different code blocks to improve development efficiency, so Coly can be used as a software Runtime Framework.
Coly only synchronizes variables of specific types that were specially developed for Coly, while **all Coly code is synchronized**.
Support for standalone functions written in other languages is still under development.

**We strongly recommend that you successfully compile your code block before placing it into a Coly code block.**

### Features

- Coly synchronizes the variables in your code that use the auto-sync variable types defined by Coly. Usage is simple: just assign values to Coly variables. If you need to use a Coly variable, read the Coly variable.
- By default, we support **C++** and **Python**. If you need variable synchronization for other languages, please write your own synchronization program or search online for an available one. **However, please note that if you use programs from the internet, we cannot guarantee the safety of your computer or code. If you do not trust the developer, please back up your code.**
- ~~**`import` in InteractiveColy is unavailable because of Coly performance optimizations!**~~ **Starting from v0.3.0, `import` became a new command that you can use in InteractiveColy, and the original performance optimizations were not removed. We kept both parts of the code.**
- ~~Please note that if you frequently use languages that require compilation, your language may **be recompiled**. This issue will be fixed in a future update.~~ **Fixed in v0.3.0 by adding a compiled-state check to save time. Please note that your code may be replaced after compilation; this will be fixed later in SafeColy.**
- **SafeColy Plan**: SafeColy is Coly's proprietary tool for encrypting and storing your code using GXPass technology while keeping the source code only in memory; this does not mean SafeColy is a closed-source project. **SafeColy will always remain an open-source project together with Coly.**
  - SafeColy technical details: Use the SafeColy toolchain to input your `.cly` script, which outputs a `.cpp` file and compiles it automatically. Every time you compile with SafeColy, the resulting file will be different, even for the same source file, because SafeColy uses random strings as encryption and decryption passwords.
  - SafeColy application: As NCSoft's first fully refined compiled programming language with an interpreted core, SafeColy will be used in the upgraded version of GXCC as the GXCC Runtime Framework.

#### Variable Synchronization

- Starting from v0.3.0, variables in Coly support synchronization. Support for third-party languages and extensions will be added in future updates. If you need variable synchronization now, you can manually include the Coly library in your C++ code and use Coly's functions to sync variables manually. Future updates will not affect compatibility, but may cause duplicate submissions of your variables.
- ~~Your SubProcess inherits all variables from the Process and has **the same access permissions as the Process**. Please note that if a variable is undefined in the Process but used in the SubProcess, **it cannot be used even if data exists on the server**. This is due to Coly's local caching mechanism, which **does not stay synchronized with the server in real time**. This mechanism both reduces access pressure and limits the scope of variables and code, preventing code in the Process from being overwritten by code or var blocks with the same name in the SubProcess.~~ In Coly v1.3.2, this behavior was overridden due to more frequent variable synchronization.
- Different Processes cannot access each other! If you need to share data, you can write a server to create a parent process and suspend it indefinitely.
- Variable synchronization uses the network. If you agree, you can **expose the Server** so you can share your IP and data with others.

---

### Example 1

```cpp
# Note: the syntax here differs from the documentation as of Aug 31, 2024.
define code named 1 with C++
|#include <iostream>
|using namespace std;
|int main(int argc,char* argv[]){
|    cout<<"Hello World!"<<endl;
|    return 0;
|}
# Note: the syntax here differs from the documentation as of Oct 3, 2025.
use 1
# An infinite loop from the define line to the jump line; explained below.
jump 1
```

---

### Basic Syntax

Sorry, the content below is not in order. You can read through it, since Coly is a very lightweight language.

#### Comments

Coly's comment syntax is broadly similar to Python, **but it does not support Python-style multi-line comments**, **and** comments must cover an entire line, with `#` **required at the start of the line** and **no leading spaces allowed**.

#### define

`define` lets you define certain content, either `code` or `var`, and store it in a variable with the name you specify. `define` allows redefinition, but **redefined content will be stored as new content**.
In the `Example 1` above, a code block named `1` is defined using the C++ programming language and inherits all global variables defined above.
**When naming variables, you do not need to worry about restrictions: non-English text and emojis are all allowed, as long as there are no spaces, because Coly uses spaces to separate content. `$` will be treated as part of the variable name.**
In `define code` content, you need to prefix each line with `|` to distinguish the content. **Please note that you must place it at the beginning of the line; Coly will not automatically ignore whitespace here.**

Starting from **v1.5.3**, Coly supports two new types: `privatecode` and `privatevar`. They work the same as `code` and `var`, but they are not synchronized to `ColyVariableSyncService`.

Starting from **v1.9.3**, Coly supports the new `function` type, which lets you create custom commands and also override existing commands. Please note that once you override an existing command, you will no longer be able to use that command in later code in the same process. The scope is limited to the current process; code blocks in child processes are not affected, even after overriding.
For example:
```cly
define code named YourCodeName with Coly
|print $var
define function named YourFunction with YourCodeName var
YourFunction 123
# Output: 123
```

#### use

`use` lets you use a `code` block, as shown in `Example 1`.
**`use` will continue running from the current Coly reading position.**

#### usewithoutwait

`usewithoutwait` works exactly the same way as `use`, but it **does not wait for the code block to finish running**; instead, it continues to the next line immediately after starting the child process.

- The child process's standard output and standard error are captured and printed to the Coly console, but when the output appears depends on the child process itself. For example, in Python it is recommended to use `flush=True` in `print`; otherwise, output may be buffered until the process exits before being displayed.
- The child process's standard input is connected to `NUL` (Windows) or `/dev/null` (Linux), so interactive input such as `input()` cannot be used in a `usewithoutwait` code block.
- This mode is suitable for starting resident services or long-running tasks; you can use `killallsubprocess` to terminate these child processes.
- On Windows, when Coly exits, it automatically terminates child processes started by `usewithoutwait` (Job Object mechanism); on Linux, you need to use `killallsubprocess` to clean them up manually.
- For languages that require compilation (such as C++), you need to run the code block once with `use` to complete compilation, after which `usewithoutwait` can directly start the compiled program.
- On Windows, like `use`, `usewithoutwait` searches `PATH`, so Python's `py $ *` in `LanguageMap.json` can be used directly; if startup fails, Coly outputs the corresponding Win32 error code.

#### jump

`jump` lets you use `code` or `position`, as shown in `Example 1`.
**`jump` makes Coly jump to the definition location and continue running from there.**

#### Variable Reference

You can use `$varname` to reference a variable, where `varname` is the name you gave it.
**Please note that Coly does not have variables in the standard sense used by other languages. If you need variable processing, it is recommended to use another language. All variables in Coly are stored as strings and do not support arithmetic operations.**
**When synchronizing variables between code blocks, the variable type will not change.**

#### Variable-to-Code Conversion

This feature lets you write **JIT-related** content. You can store code in a variable, then use `define code named codename with $LanguageType | $CodeInfo` to convert the variable into code. After that, you can invoke your code through `use code codename`. **Please note that the variable-to-code conversion statement must be written on the same line.**

#### Code-as-Variable Conversion

This is not a function or a feature; it is a special property. Code blocks you define can be manipulated like variables, for example `$codename`.
However, for security reasons, we do not allow any operations on variable-ized code to prevent accidental damage to the code. If you need to modify the code, you must pass it into a code block for processing, **and this code block cannot be Coly**.

#### print

`print` is a **new addition** that was not present in the Coly documentation from Aug 31, 2024.
`print` lets you output content. Usage is as follows:
```Coly
define var named varname with Hello, Coly!
print $varname
print Hello, World!
```
`print` separates content with spaces, but it does not collapse spaces within the text. After referencing a variable, you need to use a space to indicate that the variable name has ended.
When you use `print`, it will automatically add a newline after output.
For example:
```
>  ./Coly.exe
Welcome to Coly!

If you are seeing this message, it means you are currently using InteractiveColy.
InteractiveColy relies on line-by-line Coly interaction, therefore the define code feature is not available in this mode.

If you need to use that feature, please edit your code in a file and then import the library into InteractiveColy.

For more information about Coly - including syntax and available features - please refer to the Coly documentation.
-----------------------------------
>>>define var named 1 with 1
>>>define var named 2 with 2
>>>print $1 $2
12
>>>print $1  $2
1 2
>>>
```

#### printwithoutanewline

`printwithoutanewline` is a variant of `print` with the same usage, but it does not automatically add a newline after output like `print` does.

#### do

`do` lets you convert variable content into code and execute it immediately in the current environment, which is useful for writing interactive Coly programs.
`do` relies on creating a new Coly processing line and executes a single line. The executed code is assigned a `fake_lineid` of `-1`, so you cannot locate the processed content, and you cannot write loops in InteractiveColy.

#### Functional Variables

Functional variables such as `Input` let you perform certain interactions while using them, and they must be declared in advance.
For example: `define var named Input`.

##### Input InputLine

`$Input` and `$InputLine` can capture user input, but `$Input` only reads up to the next space or newline, while `$InputLine` reads until the newline.
Please note that `Input` can be thought of as similar to `cin` in C++, but it is not exactly the same. After each input, you need to press Enter rather than Space.
Usage example:
```Coly
# Initially define two variables
define var named Input
define var named InputLine
# Input into both variables and display the results
printwithoutanewline Input:
print $Input
# You must use the following line after $Input; the reason is similar to the conflict between C++'s cin and getline
define var named NULL with $InputLine
printwithoutanewline InputLine:
print $InputLine
print
print Press Enter to continue...
# The NULL variable here is unused; no further processing is needed.
define var named NULL with $InputLine
```

##### OnlyCompile

`OnlyCompile` has two modes, and its default value is `false` when undefined.
If `OnlyCompile` is `true`, and the launched code uses `InitColySyncService()`, the code will exit when it reaches this macro. (C++ only)

##### NoReg

`NoReg` has two modes, and its default value is `false` when undefined.
If `NoReg` is `true`, the code block will not be registered when it starts, which means the code block cannot connect to ColyServer and cannot operate Coly variables. However, this avoids invalid login-credential registration and can also improve code block execution speed.

##### Size

`Size` is a functional variable used to get the length of a var. Usage: first `define var named Size with ...`, then use `$Size` when referencing it.
To ensure stability, `Size` does not participate in synchronization. Please assign `Size` once before each use, but one assigned value of `Size` can be used multiple times.
For example:
```cly
# This is a simple addition demonstration
define var named Input
define var named a with $Input
# Please note: if you need to create an empty variable, use privatevar. For performance reasons, empty vars are not synced to the server.
define privatevar named i
define position named loop
define var named Size with $i
ifn $Size $a define var named i with $i #
ifn $Size $a jump loop
define var named b with $Input
define privatevar named i2
define position named loop
define var named Size with $i2
ifn $Size $b define var named i2 with $i2 #
ifn $Size $b jump loop
define var named c with $i $i2
define var named Size with $c
print $Size
```

##### ASCII

`ASCII` lets you assign a value to it and obtain the character corresponding to that ASCII value. Please note that you must input numbers.
For example:
```cly
define var named ASCII with 65
print $ASCII
# Should output A
```

##### ColyVersion

`ColyVersion` lets you access the current Coly version. Please note that the Server and Coly should be a matched pair, so `ColyVersion` can represent the version of the entire Coly core.
Please note that, like `Input` and `InputLine`, `ColyVersion` must be defined in advance before use.
For example:
```
define var named ColyVersion
print $ColyVersion
# Should output a version number like '2.4.2'; the output does not include quotes.
```

##### [Language]:

This series of functional variables overrides the settings in `LanguageMap.json` in memory. Since they override the settings, you cannot use these variables to read the settings.

###### [Language]:needcompile

This variable defines whether your language needs compilation; the value should be `true` or `false`.
This must be defined for both interpreted and compiled languages.

###### [Language]:extension

This variable defines the file extension format of your language.
If you only want to use the `[Language]:` series variables to invoke system commands, you should still define this variable.

###### [Language]:compilerun

This variable defines the command required to compile and run your language.

###### [Language]:run

This variable defines the command required to run your language. **Please note that if the language is interpreted, use this variable. If you are using compiled variables, you also need to define this variable for performance optimization.**

Example content:
```cly
# Define language content
define var named Call:needcompile with true
define var named Call:extension with .txt
define var named Call:run with start cmd
define var named Call:compilerun with start notepad
# You must define a code block that uses the language type you defined
define code named 1 with Call
# First call uses notepad, via compilerun
use 1
# Next call uses cmd, via run because of Coly's performance optimization
use 1
```

###### Code File Parameters

- `$`: Represents the full path of the source code file
- `^`: Represents the full path of the source code file with the extension removed
- `*`: Represents the `subprocessid`; Coly auto-sync variables depend on this for subprocess registration.

#### if ifn

`if` and `ifn` are **new additions**.
`if` and `ifn` can determine whether two variables are equal in Coly. If they are equal, `if` executes the following `code`, while `ifn` does not. If they are not equal, the opposite happens.
**Please note that the variable `type` values `code` and `var` do not affect comparison. The two items being compared must both be variables; if you want to compare against a constant, define a `privatevar` first.**
Usage:
```Coly
if $var1 $var2 [Coly Code]
ifn $var1 $var2 [Coly Code]
```
Here, `[Coly Code]` represents executable Coly code and is limited to a single line.
For example:
```Coly
define var named 1 with 1
define var named 2 with 1
if $1 $2 print 1
```
The result will output `1`.

#### Library Files

Library files are a **new addition** that was not shown in the Aug 31, 2024 documentation.
You can use code blocks provided by others by importing library files. The method is `import lib ...`
Starting in v0.3.0, **ColyVariableSyncService** was introduced, and you can use `import lib ...` in interactive mode.
Please note that you do not need to use escape characters on Windows.

#### commitvaroperation

`commitvaroperation` lets you send requests directly to **ColyVariableSyncService** for a more flexible development workflow.
**Please note that if a problem occurs, you will receive an error message, and it will also appear in the Server console/log. You must resolve the impact of the error message yourself. Coly already includes error checks.**
Usage:
```Coly
# Send a request to ColyVariableSyncServer to register a subprocess.
commitvaroperation reg subprocess 123
```

##### All Requests

Below is the tree structure of available commands. Use them by starting from the root node and extending downward to the child node, **plus the additional note information.**
If you want to test manual requests, you can use the test examples in `commitvaroperation.cly`.

- set
    - var *JSON, see the VarContainer description below*
    - process *JSON, see the ProcessContainer description below*
- get
    - var *VarName*
    - process
- sync
    - var *JSON*
    - process
- del
    - var *VarName*
    - process
- reg
    - process *ProcessID, usually a timestamp*
    - subprocess *SubprocessID*
- login
    - subprocess *SubprocessID*
- wait
    - var *VarName*
    - process *ProcessID*

Below are the structure definitions of the two JSON objects. You can also obtain them through the `client` under the Coly directory:
```VariableSync
reg process test
set var {"Name":"1","Value":"1","Timestamp":1}
get var 1
get process
```

###### VarContainer JSON Structure

```JSON
{
    "Name": "VarName",
    "Value": "Your Var Value",
    "Timestamp": 123456
}
```

###### ProcessContainer JSON Structure

```JSON
{
    "var":[
        "VarID":{
            ...
        }
    ],
    "Timestamp": 123456
}
```

`VarID` is an **irreversible** A-Z string generated by the Server.
- Note: The Server uses `GXPass::num2ABC(GXPass::compile(data))` to generate the string. This method provides no security and is only used to generate a unique identifier. The version-specific warning in the GXPass library that says you must use a specific version or risk data loss does not apply, so there is no need to worry about Coly data loss, because when Coly updates you need to shut Coly down, and at that point no data is saved.


The `Timestamp` in the two JSON structures above is the timestamp of the current operation and must be determined when uploading. Timestamps are used to resolve conflicts during synchronization. However, in Coly you cannot modify only part of a variable, **so you can only assign a fixed value to `Timestamp` or use another language to modify that `Timestamp`.**

For example (where `123` is the variable name):
```VariableSync
get var 123
```

#### killallsubprocess

This is a command added starting from `v2.3.0`. It supports forcibly terminating all started subprocesses and their child processes, effectively ending the process tree except for the current process itself.
Please note that processes created by a child process must have a parent-child relationship with that subprocess, otherwise they cannot be terminated.

This command is not automatically executed when the Coly main process exits. If needed, please add it manually.

## C++ Language

In v1.0.0 we updated the runtime library written for C++. You need to understand the following two macros, one function, and one type.

### InitColySyncService();

This macro needs to be inserted on the first line of the `main` function. It automatically determines the main process's `ColyProcessID`, and requires `argc` and `argv` to be passed in. If the launch environment does not meet the code block's requirements, it will exit automatically.
You can also paste the `InitColySyncService()` code into your main function for custom behavior.
If you define `NoReg` in Coly or elsewhere and its value is `true`, your program will exit when it reaches this point.
**Please do not modify the library files to avoid compatibility issues.**

### RegColyVar(varname);

This function lets you define a variable of type `std::string`, with basic `std::string` operations available. If you find that some operations are not defined, you can manually use `varname.data.(std::string operation)` and then synchronize the variable. In other cases, this type can be mixed with `std::string`.
**Please note that after registration, the data that originally existed on the Server will be overwritten!**

### ColySyncString

This is the auto-synchronizing `std::string` variable type in `ColyCppSyncLib`, including the `string` type supported only by Coly's main process.
If you want to perform synchronization, first initialize and assign `ColySyncString`; assignment is done directly with the assignment operator, and it works with `std::string` and `char*`.
Manual use is not recommended.

### sync_variable(*varname);

This function can automatically synchronize your variable to **ColySyncServer**.
The parameter passed in is a pointer to a `ColySyncString` variable.
Manual use is not recommended.

### ReadColyVar(varname)

This lets you read data from the Server in read-only mode, after which you can use `varname` for string operations. You can implicitly convert it to `std::string` and then assign it to `ColyVariable`, which can make up for the shortcomings of `RegColyVar()`.

For example:
```cpp
#include <iostream>
#include <string>
// Add this header to your environment variables in advance, or use an absolute path
#include <ColyCppSync.hpp>
using namespace std;
int main(int argc,char* argv[]){
    InitColySyncService();
    RegColyVar(A);
    A="1234567890";
    cout<<string(A)<<endl;
    return 0;
}
```

## Python

In v1.0.0 we updated the runtime library written for Python. You need to understand the following one type.
If you want to load the sync library, you need to run `pip install .` in the `./LanguageSyncLib/ColyPythonSync/` folder.

### ColySyncString

This is a Python variable that can connect directly to Coly. Any supported operations will automatically synchronize data. If you need high-performance operations, use `string`.

#### RegColyVar(varname)

This function lets you register a `ColyVar` named `varname`.
Usage is `A = RegColyVar("A")`

#### ReadColyVar(varname)

This function lets you read an existing `ColyVar`.
Please note that the return type is not `string`; it is a read-only type, and modifications will not affect the value in `ColyServer`.

### InitColySyncService(argv)

This function lets you connect to `ColyServer` and operate on variables.


For example:
```py
import sys
from ColyPythonSync import InitColySyncService,RegColyVar
argv=sys.argv
if len(argv)<2 :
  exit()
if InitColySyncService(argv)==0 :
  exit()  # OnlyCompile compatibility
A = RegColyVar("A")
A = "Hello Coly Server!"
```

## Transmission Protocol

TODO:
