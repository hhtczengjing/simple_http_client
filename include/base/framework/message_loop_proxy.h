#pragma once
#include <functional>
#include <memory>
namespace nbase {
    class MessageLoopProxy {
    public:
        virtual ~MessageLoopProxy() = default;
    };
}
