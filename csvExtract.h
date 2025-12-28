#pragma once

#include <fstream>
#include <iostream>

struct fileCsvExtract
{

    using LineCallback = std::function<void(const std::string& line_)>;
    bool readFile(const std::string &filename, LineCallback callback = nullptr)
    {
        std::ifstream file(filename);
        if (file.is_open())
        {
            std::string line;
            int row = 0;
            while (std::getline(file, line))
            {
                //std::cout << line << std::endl;
                if (callback) callback(line);
                row++;
            }
            std::cout << "Total rows: " << row << std::endl;
            file.close();
        }
        else
        {
            std::cerr << "Unable to open file" << std::endl;
            return false;
        }
        return true;
    }
};
