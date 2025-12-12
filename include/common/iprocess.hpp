#pragma once
#include <string>
#include <vector>

class IProcess {
public:
    virtual void start(const std::string& sub_action="", const std::vector<std::string>& args={}) = 0;
    virtual void stop(const std::string& sub_action="", const std::vector<std::string>& args={}) = 0;
    virtual void run(const std::string& sub_action="", const std::vector<std::string>& args={}) = 0;
    virtual ~IProcess() = default;
};