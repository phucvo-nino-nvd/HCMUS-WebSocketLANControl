#pragma once
#include <string>
#include <vector>
#include <memory>

class Session; // Forward declaration
class IProcess {
public:
    virtual void start(std::shared_ptr<Session> session, const std::string& sub_action="", const std::vector<std::string>& args={}) = 0;
    virtual void stop(std::shared_ptr<Session> session, const std::string& sub_action="", const std::vector<std::string>& args={}) = 0;
    virtual void run(std::shared_ptr<Session> session, const std::string& sub_action="", const std::vector<std::string>& args={}) = 0;
    virtual ~IProcess() = default;
};