#pragma once

#include <memory>

class AppServices
{
public:
    AppServices();
    ~AppServices();
    int run(int argc, char *argv[]);

private:
    struct Late;
    std::unique_ptr<Late> m_late;
};
