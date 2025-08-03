#include <fstream>
#include <iostream>

#include "Interpreter.h"
#include "Tokenizer.h"

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Error: Please provide exactly 1 argument - filename\n";
        std::cerr << "Usage: " << argv[0] << " <filename>\n";
        return 1;
    }
    std::ifstream codefile(argv[1]);
    if (!codefile.is_open()) {
        std::cerr << "Error: Failed to open file: " << argv[1] << "\n";
        return 1;
    }

    QWERTY_Tokenizer tokenizer(codefile);
    tokenizer.tokenize();

    codefile.close();

    Interpreter intr(tokenizer.tokens);
    // printTokens(tokenizer.tokens);
    intr.codeProcessing();

    return 0;
}