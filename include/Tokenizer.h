#ifndef TOKENIZER_H
#define TOKENIZER_H

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <iostream>
#include <string_view>
#include <unordered_set>
#include <vector>

enum class TokenTypes {
    KEYWORD,
    TYPE,
    OPERATOR,
    SEPARATOR,
    COMMENT,
    VARIABLE,
    NUMBER,
    STRING_LITERAL,
    CHAR_LITERAL,
    OTHER
};

struct Token {
    std::string value;
    TokenTypes type;
};

namespace syntax {

constexpr std::array<std::string_view, 3> KEYWORDS = {
    "print", "if", "else"  // construtions
};

constexpr std::array<std::string_view, 4> TYPES = {
    "int", "char", "float", "string"  // data types
};

constexpr std::array<std::string_view, 11> OPERATORS = {
    "=", ">", "<", "==", "+", "-", "*", "/", "!=", "<=", ">="  //
};

constexpr std::string_view SEPARATORS = "(){};,";

constexpr std::array<std::string_view, 3> ONELINE_COMMENTS = {
    "//",          // C
    "#",           // python
    "<qweSingle>"  // qwertyLang
};

struct CommentDelimiters {
    std::string_view open;
    std::string_view close;
};

constexpr std::array MULTILINE_COMMENTS = {
    CommentDelimiters{"/*", "*/"},       // C
    CommentDelimiters{"<!--", "-->"},    // HTML
    CommentDelimiters{"{-", "-}"},       // Haskell
    CommentDelimiters{"<qwe>", "<rty>"}  // qwertyLang
};

bool isKeyword(std::string_view word) {
    return std::find(KEYWORDS.begin(), KEYWORDS.end(), word) != KEYWORDS.end();
}

bool isType(std::string_view word) {
    return std::find(TYPES.begin(), TYPES.end(), word) != TYPES.end();
}

bool isOperator(std::string_view word) {
    return std::find(OPERATORS.begin(), OPERATORS.end(), word) != OPERATORS.end();
}

bool isSeparator(char c) {
    return SEPARATORS.find(c) != std::string_view::npos;
}

}  // namespace syntax

class QWERTY_Tokenizer {
private:
    std::vector<char> content;
    size_t pos;
    bool m_isMultilineComment;

    char peekChar() { return (pos < content.size()) ? content[pos] : '\0'; }

    bool eof() { return pos >= content.size(); }

    char getChar() {
        if (pos < content.size()) {
            return content[pos++];
        }
        return '\0';
    }

    void skipWhitespace() {
        while (!eof() && isspace(peekChar())) {
            getChar();
        }
    }

    bool checkSequence(std::string_view seq) {
        if (pos + seq.size() > content.size()) {
            return false;
        }
        for (size_t i = 0; i < seq.size(); ++i) {
            if (content[pos + i] != seq[i]) {
                return false;
            }
        }
        return true;
    }

public:
    std::vector<Token> tokens;

    QWERTY_Tokenizer(std::ifstream& file) : m_isMultilineComment(false) {
        // all file in mem
        file.seekg(0, std::ios::end);
        size_t size = file.tellg();
        file.seekg(0, std::ios::beg);
        content.resize(size);
        file.read(content.data(), size);
        pos = 0;
    }

    void tokenize() {
        tokens.clear();
        while (!eof()) {
            skipWhitespace();
            if (eof())
                break;

            // multiline comments processing
            if (m_isMultilineComment) {
                bool foundClosing = false;
                for (const auto& delim : syntax::MULTILINE_COMMENTS) {
                    if (checkSequence(delim.close)) {
                        for (size_t i = 0; i < delim.close.size(); ++i) {
                            getChar();
                        }
                        m_isMultilineComment = false;
                        foundClosing         = true;
                        break;
                    }
                }
                if (foundClosing)
                    continue;
                getChar();
                continue;
            }

            // oneline comments processing
            bool foundOnelineComment = false;
            for (const auto& comment : syntax::ONELINE_COMMENTS) {
                if (checkSequence(comment)) {
                    while (!eof() && peekChar() != '\n') {
                        getChar();
                    }
                    if (!eof() && peekChar() == '\n') {
                        getChar();
                    }
                    foundOnelineComment = true;
                    break;
                }
            }
            if (foundOnelineComment)
                continue;

            // miltiline comments check
            bool foundMultilineStart = false;
            for (const auto& delim : syntax::MULTILINE_COMMENTS) {
                if (checkSequence(delim.open)) {
                    for (size_t i = 0; i < delim.open.size(); ++i) {
                        getChar();
                    }
                    m_isMultilineComment = true;
                    foundMultilineStart  = true;
                    break;
                }
            }
            if (foundMultilineStart)
                continue;

            // operators processing
            bool foundOperator = false;
            for (int opLen = 2; opLen >= 1; --opLen) {
                if (pos + opLen <= content.size()) {
                    std::string candidate(content.begin() + pos, content.begin() + pos + opLen);
                    if (syntax::isOperator(candidate)) {
                        tokens.push_back({candidate, TokenTypes::OPERATOR});
                        pos += opLen;
                        foundOperator = true;
                        break;
                    }
                }
            }
            if (foundOperator)
                continue;

            char c = peekChar();

            // separators
            if (syntax::isSeparator(c)) {
                tokens.push_back({std::string(1, c), TokenTypes::SEPARATOR});
                getChar();
                continue;
            }

            // string literals
            if (c == '"') {
                getChar();
                std::string str;
                while (!eof() && peekChar() != '"') {
                    str += getChar();
                }
                if (!eof() && peekChar() == '"') {
                    getChar();
                }
                tokens.push_back({str, TokenTypes::STRING_LITERAL});
                continue;
            }

            // char literals
            if (c == '\'') {
                getChar();
                std::string chr;
                if (!eof() && peekChar() != '\'') {
                    chr += getChar();
                }
                if (!eof() && peekChar() == '\'') {
                    getChar();
                }
                tokens.push_back({chr, TokenTypes::CHAR_LITERAL});
                continue;
            }

            // numbers (dec and hex)
            if (isdigit(c) || (c == '.' && pos + 1 < content.size() && isdigit(content[pos + 1]))) {
                std::string num;
                if (c == '0' && pos + 1 < content.size() && (content[pos + 1] == 'x' || content[pos + 1] == 'X')) {
                    num += getChar();  // '0'
                    num += getChar();  // 'x' or 'X'
                    while (!eof() && isxdigit(peekChar())) {
                        num += getChar();
                    }
                } else {
                    bool hasDot = false;
                    while (!eof() && (isdigit(peekChar()) || (!hasDot && peekChar() == '.'))) {
                        if (peekChar() == '.')
                            hasDot = true;
                        num += getChar();
                    }
                }
                tokens.push_back({num, TokenTypes::NUMBER});
                continue;
            }

            // vars
            if (c == '$') {
                std::string var;
                var += getChar();  // '$'
                while (!eof() && (isalnum(peekChar()) || peekChar() == '_')) {
                    var += getChar();
                }
                tokens.push_back({var, TokenTypes::VARIABLE});
                continue;
            }

            // keywords
            if (isalpha(c)) {
                std::string word;
                while (!eof() && (isalnum(peekChar()) || peekChar() == '_')) {
                    word += getChar();
                }
                if (syntax::isKeyword(word)) {
                    tokens.push_back({word, TokenTypes::KEYWORD});
                } else if (syntax::isType(word)) {
                    tokens.push_back({word, TokenTypes::TYPE});
                } else {
                    tokens.push_back({word, TokenTypes::OTHER});
                }
                continue;
            }

            // unordered characters
            // tokens.push_back({std::string(1, c), TokenTypes::OTHER});
            getChar();
        }
    }
};

void printTokens(const std::vector<Token>& tokens) {
    for (const auto& token : tokens) {
        switch (token.type) {
        case TokenTypes::KEYWORD:
            std::cout << "KEYWORD";
            break;
        case TokenTypes::TYPE:
            std::cout << "TYPE";
            break;
        case TokenTypes::OPERATOR:
            std::cout << "OPERATOR";
            break;
        case TokenTypes::SEPARATOR:
            std::cout << "SEPARATOR";
            break;
        case TokenTypes::COMMENT:
            std::cout << "COMMENT";
            break;
        case TokenTypes::VARIABLE:
            std::cout << "VARIABLE";
            break;
        case TokenTypes::NUMBER:
            std::cout << "NUMBER";
            break;
        case TokenTypes::STRING_LITERAL:
            std::cout << "STRING_LITERAL";
            break;
        case TokenTypes::CHAR_LITERAL:
            std::cout << "CHAR_LITERAL";
            break;
        case TokenTypes::OTHER:
            std::cout << "OTHER";
            break;
        }
        std::cout << ": " << token.value << std::endl;
    }
}

#endif  // TOKENIZER_H