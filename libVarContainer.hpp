#ifndef __LIBVARCONTAINER_HPP__
#define __LIBVARCONTAINER_HPP__

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <sstream>
#include "json.hpp"

using namespace std;
using json = nlohmann::json;

// 变量结构体
struct VarContainer{
    string Name;
    string Value;
    long long Timestamp;
    mutable mutex m;
    bool Deleted{false};

    VarContainer() = default;
    VarContainer(const VarContainer& other){
        lock_guard<mutex> lock(other.m);
        Name = other.Name;
        Value = other.Value;
        Timestamp = other.Timestamp;
        Deleted = other.Deleted;
    }
    VarContainer& operator=(const VarContainer& other){
        if(this == &other){
            return *this;
        }
        scoped_lock lock(m, other.m);
        Name = other.Name;
        Value = other.Value;
        Timestamp = other.Timestamp;
        Deleted = other.Deleted;
        return *this;
    }
    VarContainer(VarContainer&& other) noexcept {
        lock_guard<mutex> lock(other.m);
        Name = move(other.Name);
        Value = move(other.Value);
        Timestamp = other.Timestamp;
        Deleted = other.Deleted;
    }
    VarContainer& operator=(VarContainer&& other) noexcept {
        if(this == &other){
            return *this;
        }
        scoped_lock lock(m, other.m);
        Name = move(other.Name);
        Value = move(other.Value);
        Timestamp = other.Timestamp;
        Deleted = other.Deleted;
        return *this;
    }

    // 同步方法
    void Sync(VarContainer& other) {
        scoped_lock lock(m, other.m);
        if (other.Timestamp >= Timestamp) {
            Name = other.Name;
            Value = other.Value;
            Timestamp = other.Timestamp;
        } else {
            other.Name = Name;
            other.Value = Value;
            other.Timestamp = Timestamp;
        }
    }

    // JSON 序列化
    json to_json() const {
        lock_guard<mutex> lock(m);
        return json{
            {"Name", Name},
            {"Value", Value},
            {"Timestamp", Timestamp}
        };
    }
    
    // JSON 反序列化
    void from_json(const json& j) {
        lock_guard<mutex> lock(m);
        Name = j.value("Name", "");
        Value = j.value("Value", "");
        Timestamp = j.value("Timestamp", 0);
        Deleted = false;
    }
};

// 进程容器结构体
struct ProcessContainer {
    map<string, shared_ptr<VarContainer>> Vars;
    long long Timestamp;
    mutable mutex m;
    bool Deleted{false};

    ProcessContainer() = default;
    ProcessContainer(const ProcessContainer& other){
        lock_guard<mutex> lock(other.m);
        Vars = other.Vars;
        Timestamp = other.Timestamp;
        Deleted = other.Deleted;
    }
    ProcessContainer& operator=(const ProcessContainer& other){
        if(this == &other){
            return *this;
        }
        scoped_lock lock(m, other.m);
        Vars = other.Vars;
        Timestamp = other.Timestamp;
        Deleted = other.Deleted;
        return *this;
    }
    ProcessContainer(ProcessContainer&& other) noexcept {
        lock_guard<mutex> lock(other.m);
        Vars = move(other.Vars);
        Timestamp = other.Timestamp;
        Deleted = other.Deleted;
    }
    ProcessContainer& operator=(ProcessContainer&& other) noexcept {
        if(this == &other){
            return *this;
        }
        scoped_lock lock(m, other.m);
        Vars = move(other.Vars);
        Timestamp = other.Timestamp;
        Deleted = other.Deleted;
        return *this;
    }

    // 同步方法
    void Sync(ProcessContainer& other) {
        scoped_lock lock(m, other.m);
        if (other.Timestamp >= Timestamp) {
            Vars = other.Vars;
            Timestamp = other.Timestamp;
            Deleted = other.Deleted;
        } else {
            other.Vars = Vars;
            other.Timestamp = Timestamp;
            other.Deleted = Deleted;
        }
    }

    // JSON 序列化
    json to_json() const {
        lock_guard<mutex> lock(m);
        json vars_json;
        for (auto iter = Vars.begin(); iter != Vars.end(); ++iter) {
            if(iter->second){
                vars_json[iter->first] = iter->second->to_json();
            }
        }
        return json{
            {"vars", vars_json},
            {"Timestamp", Timestamp}
        };
    }
    
    // JSON 反序列化
    void from_json(const json& j) {
        lock_guard<mutex> lock(m);
        Vars.clear();
        if (j.contains("vars") && j["vars"].is_object()) {
            const json& vars_json = j["vars"];
            for (auto iter = vars_json.begin(); iter != vars_json.end(); ++iter) {
                auto var = make_shared<VarContainer>();
                var->from_json(iter.value());
                Vars[iter.key()] = var;
            }
        }
        Timestamp = j.value("Timestamp", 0);
        Deleted = false;
    }
};

// 内存容器结构体
struct MemoryContainer {
    map<string, shared_ptr<ProcessContainer>> process_container;
    long long Timestamp;

    // 同步方法
    void Sync(MemoryContainer& other) {
        if (other.Timestamp >= Timestamp) {
            process_container = other.process_container;
            Timestamp = other.Timestamp;
        } else {
            other.process_container = process_container;
            other.Timestamp = Timestamp;
        }
    }

    // JSON 序列化
    json to_json() const {
        json processes_json;
        for (auto iter = process_container.begin(); iter != process_container.end(); ++iter) {
            if(iter->second){
                processes_json[iter->first] = iter->second->to_json();
            }
        }
        return json{
            {"process_container", processes_json},
            {"Timestamp", Timestamp}
        };
    }

    // JSON 反序列化
    void from_json(const json& j) {
        process_container.clear();
        if (j.contains("process_container") && j["process_container"].is_object()) {
            const json& proc_json = j["process_container"]; 
            for (auto iter = proc_json.begin(); iter != proc_json.end(); ++iter) {
                auto pc = make_shared<ProcessContainer>();
                pc->from_json(iter.value());
                process_container[iter.key()] = pc;
            }
        }
        Timestamp = j.value("Timestamp", 0);
    }

    // 清除所有数据
    void clear() {
        process_container.clear();
        Timestamp = 0;
    }
};

#endif // __LIBVARCONTAINER_HPP__
