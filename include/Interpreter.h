#ifndef INTERPRETER_H
#define INTERPRETER_H

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <variant>
#include <vector>

#include "Tokenizer.h"

enum class DataType { INT, CHAR, FLOAT, STRING };

template <DataType D>
struct DataTypeToCPP;
template <>
struct DataTypeToCPP<DataType::INT> {
    using type = int;
};
template <>
struct DataTypeToCPP<DataType::CHAR> {
    using type = char;
};
template <>
struct DataTypeToCPP<DataType::FLOAT> {
    using type = float;
};
template <>
struct DataTypeToCPP<DataType::STRING> {
    using type = std::string;
};

template <DataType D>
using DataTypeToCPP_t = typename DataTypeToCPP<D>::type;

class Variable {
    using VariableData = std::variant<int, float, char, std::string>;
    DataType type;
    VariableData data;

public:
    Variable() : type(DataType::INT), data(0) {}
    template <DataType D>
    Variable(DataTypeToCPP_t<D> value) : type(D), data(value) {}
    Variable(DataType type, VariableData value) : type(type), data(value) {}

    DataType getType() const { return type; }

    template <DataType D>
    DataTypeToCPP_t<D> get() const {
        if (type != D) {
            throw std::runtime_error("Type mismatch in Variable::get()");
        }
        return std::get<DataTypeToCPP_t<D>>(data);
    }
};

class Interpreter {
private:
    const std::vector<Token> tokens;
    std::map<std::string, Variable> variables;
    size_t pos = 0;

    Token currentToken() const {
        if (pos >= tokens.size()) {
            throw std::runtime_error("Unexpected end of tokens");
        }
        return tokens[pos];
    }

    void nextToken() {
        if (pos < tokens.size()) {
            pos++;
        }
    }

    bool match(TokenTypes type, const std::string& value = "") {
        if (pos >= tokens.size())
            return false;
        const Token& t = tokens[pos];
        return (t.type == type && (value.empty() || t.value == value));
    }

    void expect(TokenTypes type, const std::string& value = "") {
        if (pos >= tokens.size()) {
            throw std::runtime_error("Unexpected end of tokens\tpos: " + std::to_string(pos));
        }
        const Token& t = tokens[pos];
        if (t.type != type || (!value.empty() && t.value != value)) {
            throw std::runtime_error("Unexpected token: expected " + value + " but got " + t.value +
                                     "\tpos: " + std::to_string(pos));
        }
    }

    std::string substituteVariables(const std::string& str) {
        std::string result;
        for (size_t i = 0; i < str.length();) {
            if (str[i] == '\\' && i + 1 < str.length() && str[i + 1] == '$') {
                result += '$';
                i += 2;
            } else if (str[i] == '$') {
                size_t start = i;
                size_t j     = i + 1;
                while (j < str.length() && (isalnum(str[j]) || str[j] == '_')) {
                    j++;
                }
                std::string varName = str.substr(start, j - start);
                i                   = j;

                auto it = variables.find(varName);
                if (it != variables.end()) {
                    const Variable& var = it->second;
                    switch (var.getType()) {
                    case DataType::INT:
                        result += std::to_string(var.get<DataType::INT>());
                        break;
                    case DataType::FLOAT: {
                        float val = var.get<DataType::FLOAT>();
                        std::ostringstream oss;
                        oss << std::fixed << std::setprecision(6) << val;
                        result += oss.str();
                        break;
                    }
                    case DataType::CHAR:
                        result += std::string(1, var.get<DataType::CHAR>());
                        break;
                    case DataType::STRING:
                        result += var.get<DataType::STRING>();
                        break;
                    }
                } else {
                    result += varName;
                }
            } else {
                result += str[i];
                i++;
            }
        }
        return result;
    }

    Variable parseOperand() {
        if (match(TokenTypes::TYPE)) {
            std::string typeStr = currentToken().value;
            nextToken();
            DataType type;
            if (typeStr == "int")
                type = DataType::INT;
            else if (typeStr == "float")
                type = DataType::FLOAT;
            else if (typeStr == "char")
                type = DataType::CHAR;
            else if (typeStr == "string")
                type = DataType::STRING;
            else
                throw std::runtime_error("Unknown type: " + typeStr);

            if (type == DataType::INT) {
                expect(TokenTypes::NUMBER);
                std::string numStr = currentToken().value;
                nextToken();
                int value;
                if (numStr.size() > 2 && numStr[0] == '0' && (numStr[1] == 'x' || numStr[1] == 'X')) {
                    value = std::stoi(numStr.substr(2), nullptr, 16);
                } else {
                    value = std::stoi(numStr);
                }
                return Variable(type, value);
            } else if (type == DataType::FLOAT) {
                expect(TokenTypes::NUMBER);
                float value = std::stof(currentToken().value);
                nextToken();
                return Variable(type, value);
            } else if (type == DataType::CHAR) {
                expect(TokenTypes::CHAR_LITERAL);
                char value = currentToken().value[0];
                nextToken();
                return Variable(type, value);
            } else if (type == DataType::STRING) {
                expect(TokenTypes::STRING_LITERAL);
                std::string value = currentToken().value;
                nextToken();
                return Variable(type, value);
            }
        } else if (match(TokenTypes::VARIABLE)) {
            std::string varName = currentToken().value;
            nextToken();
            auto it = variables.find(varName);
            if (it == variables.end()) {
                throw std::runtime_error("Undefined variable: " + varName);
            }
            return it->second;
        }
        throw std::runtime_error("Expected operand");
    }

    Variable parseExpression() {
        Variable left = parseOperand();

        if (pos < tokens.size() && tokens[pos].type == TokenTypes::OPERATOR) {
            std::string op = tokens[pos].value;
            nextToken();

            Variable right = parseOperand();

            if (op == "+") {
                if (left.getType() == DataType::STRING || right.getType() == DataType::STRING) {
                    std::ostringstream oss;
                    oss << variableToString(left) << variableToString(right);
                    return Variable(DataType::STRING, oss.str());
                } else if (left.getType() == DataType::INT && right.getType() == DataType::INT) {
                    int l = left.get<DataType::INT>();
                    int r = right.get<DataType::INT>();
                    return Variable(DataType::INT, l + r);
                } else if (left.getType() == DataType::FLOAT || right.getType() == DataType::FLOAT) {
                    float l = convertToFloat(left);
                    float r = convertToFloat(right);
                    return Variable(DataType::FLOAT, l + r);
                }
            } else if (op == "-") {
                if (left.getType() == DataType::INT && right.getType() == DataType::INT) {
                    int l = left.get<DataType::INT>();
                    int r = right.get<DataType::INT>();
                    return Variable(DataType::INT, l - r);
                } else if (left.getType() == DataType::FLOAT || right.getType() == DataType::FLOAT) {
                    float l = convertToFloat(left);
                    float r = convertToFloat(right);
                    return Variable(DataType::FLOAT, l - r);
                }
            } else if (op == "*") {
                if (left.getType() == DataType::INT && right.getType() == DataType::INT) {
                    int l = left.get<DataType::INT>();
                    int r = right.get<DataType::INT>();
                    return Variable(DataType::INT, l * r);
                } else if (left.getType() == DataType::FLOAT || right.getType() == DataType::FLOAT) {
                    float l = convertToFloat(left);
                    float r = convertToFloat(right);
                    return Variable(DataType::FLOAT, l * r);
                }
            } else if (op == "/") {
                if (left.getType() == DataType::INT && right.getType() == DataType::INT) {
                    int r_val = right.get<DataType::INT>();
                    if (r_val == 0)
                        throw std::runtime_error("Division by zero");
                    return Variable(DataType::INT, left.get<DataType::INT>() / r_val);
                } else if (left.getType() == DataType::FLOAT || right.getType() == DataType::FLOAT) {
                    float r_val = convertToFloat(right);
                    if (r_val == 0)
                        throw std::runtime_error("Division by zero");
                    return Variable(DataType::FLOAT, convertToFloat(left) / r_val);
                }
            } else if (op == "==") {
                bool equal = variableToString(left) == variableToString(right);
                return Variable(DataType::INT, equal ? 1 : 0);
            } else if (op == "!=") {
                bool not_equal = variableToString(left) != variableToString(right);
                return Variable(DataType::INT, not_equal ? 1 : 0);
            } else if (op == ">") {
                if (left.getType() == DataType::INT && right.getType() == DataType::INT) {
                    return Variable(DataType::INT, left.get<DataType::INT>() > right.get<DataType::INT>() ? 1 : 0);
                } else if (left.getType() == DataType::FLOAT || right.getType() == DataType::FLOAT) {
                    float l = convertToFloat(left);
                    float r = convertToFloat(right);
                    return Variable(DataType::INT, l > r ? 1 : 0);
                }
            } else if (op == "<") {
                if (left.getType() == DataType::INT && right.getType() == DataType::INT) {
                    return Variable(DataType::INT, left.get<DataType::INT>() < right.get<DataType::INT>() ? 1 : 0);
                } else if (left.getType() == DataType::FLOAT || right.getType() == DataType::FLOAT) {
                    float l = convertToFloat(left);
                    float r = convertToFloat(right);
                    return Variable(DataType::INT, l < r ? 1 : 0);
                }
            } else if (op == ">=") {
                if (left.getType() == DataType::INT && right.getType() == DataType::INT) {
                    return Variable(DataType::INT, left.get<DataType::INT>() >= right.get<DataType::INT>() ? 1 : 0);
                } else if (left.getType() == DataType::FLOAT || right.getType() == DataType::FLOAT) {
                    float l = convertToFloat(left);
                    float r = convertToFloat(right);
                    return Variable(DataType::INT, l >= r ? 1 : 0);
                }
            } else if (op == "<=") {
                if (left.getType() == DataType::INT && right.getType() == DataType::INT) {
                    return Variable(DataType::INT, left.get<DataType::INT>() <= right.get<DataType::INT>() ? 1 : 0);
                } else if (left.getType() == DataType::FLOAT || right.getType() == DataType::FLOAT) {
                    float l = convertToFloat(left);
                    float r = convertToFloat(right);
                    return Variable(DataType::INT, l <= r ? 1 : 0);
                }
            }
            throw std::runtime_error("Unsupported operator: " + op);
        }
        return left;
    }

    float convertToFloat(const Variable& var) {
        switch (var.getType()) {
        case DataType::INT:
            return static_cast<float>(var.get<DataType::INT>());
        case DataType::FLOAT:
            return var.get<DataType::FLOAT>();
        default:
            throw std::runtime_error("Cannot convert to float");
        }
    }

    std::string variableToString(const Variable& var) {
        switch (var.getType()) {
        case DataType::INT:
            return std::to_string(var.get<DataType::INT>());
        case DataType::FLOAT: {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(6) << var.get<DataType::FLOAT>();
            return oss.str();
        }
        case DataType::CHAR:
            return std::string(1, var.get<DataType::CHAR>());
        case DataType::STRING:
            return var.get<DataType::STRING>();
        default:
            throw std::runtime_error("Cannot convert to string");
        }
    }

    void skipBlock() {
        int depth = 1;
        nextToken();
        while (depth > 0 && pos < tokens.size()) {
            if (tokens[pos].type == TokenTypes::SEPARATOR) {
                if (tokens[pos].value == "{")
                    depth++;
                else if (tokens[pos].value == "}")
                    depth--;
            }
            nextToken();
        }
        // std::cout << "pos: " << pos << std::endl;
    }

    void runBlock() {  // TODO: add nextToken() to function
        int depth = 1;
        while (depth > 0 && pos < tokens.size()) {
            // std::cout << "RUNpos: " << pos << std::endl;
            if (tokens[pos].type == TokenTypes::SEPARATOR) {
                if (tokens[pos].value == "{")
                    depth++;
                else if (tokens[pos].value == "}")
                    depth--;
                if (depth == 0)
                    break;
            }
            if (depth > 0)
                parseStatement();
        }
    }

    void parsePrint() {
        nextToken();
        expect(TokenTypes::SEPARATOR, "(");
        nextToken();
        expect(TokenTypes::STRING_LITERAL);
        std::string str = currentToken().value;
        nextToken();
        expect(TokenTypes::SEPARATOR, ")");
        nextToken();
        expect(TokenTypes::SEPARATOR, ";");
        nextToken();
        std::cout << substituteVariables(str) << std::endl;
    }

    void parseAssignment() {
        std::string varName = currentToken().value;
        nextToken();
        expect(TokenTypes::OPERATOR, "=");
        nextToken();
        Variable value = parseExpression();
        expect(TokenTypes::SEPARATOR, ";");
        nextToken();
        variables[varName] = value;
    }

    bool evaluateCondition(const Variable& cond) {
        switch (cond.getType()) {
        case DataType::INT:
            return cond.get<DataType::INT>() != 0;
        case DataType::FLOAT:
            return cond.get<DataType::FLOAT>() != 0.0f;
        case DataType::CHAR:
            return cond.get<DataType::CHAR>() != '\0';
        case DataType::STRING:
            return !cond.get<DataType::STRING>().empty();
        default:
            return false;
        }
    }

    void parseIf() {
        nextToken();  // Skip 'if'
        expect(TokenTypes::SEPARATOR, "(");
        nextToken();
        Variable cond = parseExpression();
        expect(TokenTypes::SEPARATOR, ")");
        nextToken();
        expect(TokenTypes::SEPARATOR, "{");
        nextToken();

        if (evaluateCondition(cond)) {
            runBlock();  // TODO: add nextToken() to function
            nextToken();
            skipRemainingConditionals();
        } else {
            skipBlock();
            parseElseIfOrElse();
        }
    }

    void skipRemainingConditionals() {
        while (pos < tokens.size()) {
            if (match(TokenTypes::KEYWORD, "else")) {
                nextToken();
                if (match(TokenTypes::KEYWORD, "if")) {
                    skipIfBlock();
                } else {
                    skipBlock();
                    break;
                }
            } else {
                break;
            }
        }
    }

    void skipIfBlock() {
        nextToken();  // Skip 'if'
        expect(TokenTypes::SEPARATOR, "(");
        while (!match(TokenTypes::SEPARATOR, ")"))
            nextToken();
        nextToken();  // Skip ')'
        expect(TokenTypes::SEPARATOR, "{");
        skipBlock();
    }

    void parseElseIfOrElse() {
        if (match(TokenTypes::KEYWORD, "else")) {
            // std::cout << "HELLO" << pos << std::endl;
            nextToken();
            if (match(TokenTypes::KEYWORD, "if")) {
                parseIf();
            } else {
                expect(TokenTypes::SEPARATOR, "{");
                nextToken();
                runBlock();  // TODO: add nextToken() to function
                nextToken();
            }
        }
    }

    void parseStatement() {
        if (match(TokenTypes::KEYWORD)) {
            std::string keyword = currentToken().value;
            if (keyword == "print") {
                parsePrint();
            } else if (keyword == "if") {
                parseIf();
                // std::cout << "pos: " << pos << std::endl;
            } else {
                throw std::runtime_error("Unknown keyword: " + keyword);
            }
        } else if (match(TokenTypes::VARIABLE)) {
            parseAssignment();
        } else {
            throw std::runtime_error("Unexpected token: " + currentToken().value + "\tpos: " + std::to_string(pos));
        }
    }

public:
    Interpreter(const std::vector<Token>& tokens) : tokens(tokens) {}

    void codeProcessing() {
        pos = 0;
        while (pos < tokens.size()) {
            parseStatement();
        }
    }
};

#endif  // INTERPRETER_H