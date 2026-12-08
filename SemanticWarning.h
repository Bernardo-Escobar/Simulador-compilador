#ifndef SEMANTICWARNING_H
#define SEMANTICWARNING_H

#include <string>

class SemanticWarning
{
private:
    std::string message;
    int position;

public:
    SemanticWarning(const std::string& msg, int pos)
        : message(msg), position(pos)
    {
    }

    std::string getMessage() const
    {
        return message;
    }

    int getPosition() const
    {
        return position;
    }
};

#endif // SEMANTICWARNING_H