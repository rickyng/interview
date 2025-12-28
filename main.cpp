#include "csvExtract.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <set>


int main() {
    std::cout << "Hello, World!" << std::endl;

    auto csvLineCallback = [](const std::string& line) {
        std::vector<std::string> tokens;
        std::istringstream tokenStream(line);
        std::string token;
        std::string section;
        std::set<std::string> interested = {
            "Statement of Funds"
        };
        // Read from the stream into 'token' until 'delimiter' is encountered
        while (std::getline(tokenStream, token, ',')) {
            tokens.push_back(token);
        }
        std::vector<std::string> headers;
        if (tokens.size() > 1) {
            section = tokens[0];
                
            if (tokens[1] == "Header" && (interested.find(section) != interested.end()))
            {
                //std::cout << "Section: " << section << std::endl;
                headers = tokens;
                std::cout << "Data Header in Section " << section << ": ";
                for (const auto& t : tokens) {
                    std::cout << t << " | ";
                }
                std::cout << std::endl;
            }
            else if (tokens[1] == "Data" && (interested.find(section) != interested.end()))
            {
                // std::cout << "Data Row in Section " << section << ": ";
                // for (const auto& t : tokens) {
                //     std::cout << t << " | ";
                // }
                // std::cout << std::endl;
            }
        }
        
    };

    fileCsvExtract extractor;
    extractor.readFile("/Users/rickyng/Downloads/U5668308_20250101_20251225.csv", csvLineCallback);
        


    return 0;
}