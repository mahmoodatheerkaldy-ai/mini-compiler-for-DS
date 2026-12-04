// ============================================================================
// Mini Compiler / Interpreter - Step 4: Final Polish & Integration
// Language: Modern C++ (C++17)
// File: main.cpp (single-file, Steps 1-4 integrated)
// ============================================================================
//
// Steps implemented:
//   Step 1: Lexer + bracket/brace validation  (std::queue<Token>, std::stack)
//   Step 2: Expression evaluator             (Shunting-Yard infix->postfix,
//                                           std::stack<double>)
//   Step 3: Statement execution & control flow (let, assignment, input, print, if)
//   Step 4: Command-line file support or built-in demo program
//
// Containers used:
//   - std::queue<Token>   : FIFO token stream (lexer -> interpreter)
//   - std::stack          : LIFO for bracket matching, operators, values
//   - std::unordered_map  : symbol table (name -> double), average O(1)
//
// Compile:
//   g++ -std=c++17 -Wall -Wextra main.cpp -o mini_lang
//
// Run:
//   ./mini_lang              # runs built-in demo program (reads input from stdin)
//   ./mini_lang script.txt   # reads and runs script.txt
// ============================================================================

#include <iostream>
#include <iomanip>
#include <string>
#include <queue>
#include <stack>
#include <unordered_map>
#include <cctype>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <sstream>

// ----------------------------------------------------------------------------
// Error reporting helper
// ----------------------------------------------------------------------------
// Prints an error with the exact source line and terminates compilation.
// [[noreturn]] tells the compiler this function never returns.
[[noreturn]] void compilerError(int line, const std::string& message) {
    std::cerr << "[Line " << line << "] Compiler Error: " << message << std::endl;
    std::exit(1);
}

// ----------------------------------------------------------------------------
// TokenType enum
// ----------------------------------------------------------------------------
enum class TokenType {
    // Keywords
    Let,      // let
    Input,    // input
    Print,    // print
    If,       // if

    // Identifiers & literals
    Identifier,
    Number,   // integer or floating point
    String,   // "string literal"

    // Multi-char operators
    EqualEqual,   // ==
    NotEqual,     // !=
    GreaterEqual, // >=
    LessEqual,    // <=
    GreaterThan,  // >
    LessThan,     // <

    // Single-char operators / symbols
    Assign,     // =
    Plus,       // +
    Minus,      // -
    Star,       // *
    Slash,      // /
    Power,      // ^ (exponentiation, right-associative)
    LeftParen,  // (
    RightParen, // )
    LeftBrace,  // {
    RightBrace, // }

    // Control
    Newline,
    Eof
};

// ----------------------------------------------------------------------------
// Token struct
// ----------------------------------------------------------------------------
struct Token {
    TokenType type;   // kind of token
    std::string lexeme; // original source text
    int line;         // source line number (1-based)

    Token(TokenType t, std::string l, int line)
        : type(t), lexeme(std::move(l)), line(line) {}
};

// ----------------------------------------------------------------------------
// Helper: convert TokenType to a human-readable string (for printing/debug)
// ----------------------------------------------------------------------------
std::string tokenTypeName(TokenType type) {
    switch (type) {
        case TokenType::Let: return "LET";
        case TokenType::Input: return "INPUT";
        case TokenType::Print: return "PRINT";
        case TokenType::If: return "IF";
        case TokenType::Identifier: return "IDENT";
        case TokenType::Number: return "NUMBER";
        case TokenType::String: return "STRING";
        case TokenType::EqualEqual: return "==";
        case TokenType::NotEqual: return "!=";
        case TokenType::GreaterEqual: return ">=";
        case TokenType::LessEqual: return "<=";
        case TokenType::GreaterThan: return ">";
        case TokenType::LessThan: return "<";
        case TokenType::Assign: return "=";
        case TokenType::Plus: return "+";
        case TokenType::Minus: return "-";
        case TokenType::Star: return "*";
        case TokenType::Slash: return "/";
        case TokenType::Power: return "^";
        case TokenType::LeftParen: return "(";
        case TokenType::RightParen: return ")";
        case TokenType::LeftBrace: return "{";
        case TokenType::RightBrace: return "}";
        case TokenType::Newline: return "NEWLINE";
        case TokenType::Eof: return "EOF";
        default: return "UNKNOWN";
    }
}

// ----------------------------------------------------------------------------
// Lexer class
// ----------------------------------------------------------------------------
// Scans raw source code character-by-character while tracking line numbers.
// Produced tokens are pushed into a std::queue<Token> in FIFO order.
//
// std::queue is a First-In-First-Out (FIFO) container adapter:
//   - push(t)   appends token t to the BACK of the queue
//   - front()   returns a reference to the token at the FRONT (oldest)
//   - pop()     removes the token at the FRONT
//   - empty()   returns true if no tokens remain
//   - size()    returns the number of tokens
//
// The underlying container defaults to std::deque, which gives efficient
// insertion/removal at both ends. Tokens are produced in source order and are
// meant to be consumed later (by the parser) in the exact same order.
class Lexer {
public:
    explicit Lexer(std::string source)
        : source_(std::move(source)), pos_(0), line_(1) {}

    // Scan the entire source and return a FIFO queue of tokens.
    std::queue<Token> tokenize() {
        std::queue<Token> tokens;

        while (pos_ < source_.size()) {
            char c = source_[pos_]; // look at current char without consuming yet

            // Newline -> Newline token (also track line numbers)
            if (c == '\n') {
                ++pos_;
                ++line_;
                tokens.push(Token(TokenType::Newline, "\\n", line_));
                continue;
            }

            // Skip spaces and tabs (they are whitespace, not tokens)
            if (c == ' ' || c == '\t' || c == '\r') {
                ++pos_;
                continue;
            }

            // Numbers: integer or floating-point (e.g. 42, 3.14)
            if (std::isdigit(static_cast<unsigned char>(c))) {
                tokens.push(scanNumber());
                continue;
            }

            // Identifiers and keywords (start with letter or underscore)
            if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
                tokens.push(scanIdentifier());
                continue;
            }

            // Multi-char operators: ==, !=, >=, <=
            // Single-char operators/symbols: =, +, -, *, /, (, ), {, }
            if (c == '=') {
                ++pos_; // consume first '='
                if (peek() == '=') { // look ahead for second '='
                    ++pos_;
                    tokens.push(Token(TokenType::EqualEqual, "==", line_));
                } else {
                    tokens.push(Token(TokenType::Assign, "=", line_));
                }
                continue;
            }

            if (c == '!') {
                ++pos_; // consume '!'
                if (peek() == '=') {
                    ++pos_;
                    tokens.push(Token(TokenType::NotEqual, "!=", line_));
                } else {
                    compilerError(line_, "Unexpected character '!' (expected '=')");
                }
                continue;
            }

            if (c == '>') {
                ++pos_; // consume '>'
                if (peek() == '=') {
                    ++pos_;
                    tokens.push(Token(TokenType::GreaterEqual, ">=", line_));
                } else {
                    tokens.push(Token(TokenType::GreaterThan, ">", line_));
                }
                continue;
            }

            if (c == '<') {
                ++pos_; // consume '<'
                if (peek() == '=') {
                    ++pos_;
                    tokens.push(Token(TokenType::LessEqual, "<=", line_));
                } else {
                    tokens.push(Token(TokenType::LessThan, "<", line_));
                }
                continue;
            }

            switch (c) {
                case '"': tokens.push(scanString()); break;
                case '+':  tokens.push(Token(TokenType::Plus, "+", line_));  break;
                case '-':  tokens.push(Token(TokenType::Minus, "-", line_)); break;
                case '*':  tokens.push(Token(TokenType::Star, "*", line_));  break;
                case '/':  tokens.push(Token(TokenType::Slash, "/", line_)); break;
                case '^':  tokens.push(Token(TokenType::Power, "^", line_));   break;
                case '(':  tokens.push(Token(TokenType::LeftParen, "(", line_));  break;
                case ')':  tokens.push(Token(TokenType::RightParen, ")", line_)); break;
                case '{':  tokens.push(Token(TokenType::LeftBrace, "{", line_));  break;
                case '}':  tokens.push(Token(TokenType::RightBrace, "}", line_)); break;
                default:
                    compilerError(line_, "Unexpected character: '" + std::string(1, c) + "'");
            }
            ++pos_;
        }

        tokens.push(Token(TokenType::Eof, "EOF", line_));
        return tokens;
    }

private:
    std::string source_; // raw source text
    size_t pos_;         // current read index into source_
    int line_;           // current source line (1-based)

    // Returns the character at pos_ without advancing.
    char peek() const {
        if (pos_ < source_.size()) return source_[pos_];
        return '\0';
    }
    // Scan an integer or floating-point number.
    // Assumes pos_ already points at the first digit.
    Token scanNumber() {
        size_t start = pos_;
        bool hasDot = false;

        while (pos_ < source_.size() &&
               (std::isdigit(static_cast<unsigned char>(source_[pos_])) ||
                source_[pos_] == '.')) {
            if (source_[pos_] == '.') {
                if (hasDot) break; // second dot -> stop scanning
                hasDot = true;
            }
            ++pos_;
        }

        std::string lexeme = source_.substr(start, pos_ - start);
        return Token(TokenType::Number, lexeme, line_);
    }

    // Scan an identifier or keyword.
    // Assumes pos_ already points at the first identifier char.
    Token scanIdentifier() {
        size_t start = pos_;
        while (pos_ < source_.size() &&
               (std::isalnum(static_cast<unsigned char>(source_[pos_])) ||
                source_[pos_] == '_')) {
            ++pos_;
        }

        std::string lexeme = source_.substr(start, pos_ - start);

        // Keyword lookup (reserved words)
        if (lexeme == "let")   return Token(TokenType::Let, lexeme, line_);
        if (lexeme == "input") return Token(TokenType::Input, lexeme, line_);
        if (lexeme == "print") return Token(TokenType::Print, lexeme, line_);
        if (lexeme == "if")    return Token(TokenType::If, lexeme, line_);

        return Token(TokenType::Identifier, lexeme, line_);
    }

    // Scan a string literal between double quotes.
    // Assumes pos_ already points at the opening quote.
    Token scanString() {
        ++pos_; // skip opening quote
        size_t start = pos_;
        while (pos_ < source_.size() && source_[pos_] != '"') {
            if (source_[pos_] == '\\' && pos_ + 1 < source_.size()) {
                ++pos_; // skip escaped char
            }
            ++pos_;
        }
        if (pos_ >= source_.size()) {
            compilerError(line_, "Unterminated string literal");
        }
        std::string lexeme = source_.substr(start, pos_ - start);
        ++pos_; // skip closing quote
        return Token(TokenType::String, lexeme, line_);
    }
};

// ----------------------------------------------------------------------------
// Bracket & Brace Validator
// ----------------------------------------------------------------------------
// Validates that all '(' ... ')' and '{' ... '}' are balanced and properly
// nested. Reports the exact line number of any error.
//
// Uses std::stack, a Last-In-First-Out (LIFO) container adapter:
//   - push(t)  places token t on TOP of the stack
//   - top()    returns a reference to the TOP token (most recently pushed)
//   - pop()    removes the TOP token
//   - empty()  returns true if no items are on the stack
//
// LIFO is exactly what nesting requires: the LAST bracket opened MUST be the
// FIRST one closed. When we see a closing bracket, we pop the most recent
// opening bracket and verify the types match.
//
// IMPORTANT: This function takes the queue by const reference and works on a
// COPY, so the original token queue is NOT destroyed and remains available
// for the parser / code generator later.
bool validateBrackets(const std::queue<Token>& tokens) {
    // Copy the queue so the original stream is preserved for later stages.
    std::queue<Token> temp = tokens;
    // Stack holds opening brackets so we can report their line numbers.
    std::stack<Token> stack;

    while (!temp.empty()) {
        Token tok = temp.front(); // inspect oldest remaining token
        temp.pop();               // remove it from the copy

        if (tok.type == TokenType::LeftParen || tok.type == TokenType::LeftBrace) {
            // Opening bracket: remember where this block started.
            stack.push(tok);
        } else if (tok.type == TokenType::RightParen) {
            if (stack.empty()) {
                compilerError(tok.line, "Unmatched closing ')'");
            }
            Token open = stack.top(); // most recent unmatched opening bracket
            stack.pop();
            if (open.type != TokenType::LeftParen) {
                compilerError(tok.line,
                    "Mismatched bracket: ')' at line " + std::to_string(tok.line) +
                    " does not match '" + tokenTypeName(open.type) +
                    "' opened at line " + std::to_string(open.line));
            }
        } else if (tok.type == TokenType::RightBrace) {
            if (stack.empty()) {
                compilerError(tok.line, "Unmatched closing '}'");
            }
            Token open = stack.top(); // most recent unmatched opening bracket
            stack.pop();
            if (open.type != TokenType::LeftBrace) {
                compilerError(tok.line,
                    "Mismatched bracket: '}' at line " + std::to_string(tok.line) +
                    " does not match '" + tokenTypeName(open.type) +
                    "' opened at line " + std::to_string(open.line));
            }
        }
    }

    // If anything is left on the stack, an opening bracket was never closed.
    if (!stack.empty()) {
        Token unclosed = stack.top();
        compilerError(unclosed.line,
            "Unclosed bracket '" + tokenTypeName(unclosed.type) +
            "' opened at line " + std::to_string(unclosed.line));
    }

    return true;
}

// ----------------------------------------------------------------------------
// Print all tokens in the queue
// ----------------------------------------------------------------------------
// Takes the queue BY VALUE so it works on a copy; the caller's original queue
// is left untouched. std::queue has no iterator, so the only way to read all
// elements is to pop them from the front until empty (FIFO order).
void printTokens(std::queue<Token> tokens) {
    std::cout << "\n--- Token Stream (FIFO order) ---\n";
    std::cout << std::left
              << std::setw(5) << "Line"
              << std::setw(12) << "Type"
              << "Lexeme\n";
    std::cout << "----------------------------------------\n";

    while (!tokens.empty()) {
        const Token& t = tokens.front(); // read the front (oldest) token
        std::cout << std::left
                  << std::setw(5) << t.line
                  << std::setw(12) << tokenTypeName(t.type)
                  << t.lexeme << "\n";
        tokens.pop(); // remove front; queue shrinks toward empty
    }

    std::cout << "----------------------------------------\n";
}

// ----------------------------------------------------------------------------
// Step 2: Expression Parser & Evaluator
// ----------------------------------------------------------------------------
// Builds on Step 1's Token and std::queue<Token>.
// Consumes expression tokens from the FRONT of the queue up to (but NOT
// including) a boundary token: newline, '{', '}', EOF, or a comparison
// operator. The boundary token is left in the queue for the next stage.
//
// Uses the Shunting-Yard algorithm:
//   1. Convert infix tokens -> postfix (RPN) using an operator std::stack.
//   2. Evaluate the postfix using a value std::stack.
//
// std::stack is a Last-In-First-Out (LIFO) container adapter:
//   - push(t)  places t on TOP of the stack
//   - top()    returns a reference to the TOP (most recently pushed) item
//   - pop()    removes the TOP item
//   - empty()  true if no items
//
// LIFO suits expression parsing: operators are deferred until we see a lower
// (or equal) precedence operator, a closing paren, or the end of the
// expression -- i.e. the most recently pushed pending operator is resolved
// first when its operands are complete.
//
// Variable lookup uses std::unordered_map<std::string, double>:
//   - a hash table giving average O(1) insert/lookup by variable name
//   - symbols[name] = value   to assign
//   - symbols.find(name)      to look up (returns end() if missing)

// ----------------------------------------------------------------------------
// Expression boundary check (stop consuming here; do NOT pop the token)
// ----------------------------------------------------------------------------
bool isExpressionBoundary(const Token& t) {
    switch (t.type) {
        case TokenType::Newline:
        case TokenType::LeftBrace:
        case TokenType::RightBrace:
        case TokenType::Eof:
        case TokenType::EqualEqual:
        case TokenType::NotEqual:
        case TokenType::GreaterEqual:
        case TokenType::LessEqual:
        case TokenType::GreaterThan:
        case TokenType::LessThan:
            return true;
        default:
            return false;
    }
}

// Operator precedence (higher binds tighter). All are left-associative.
// Returns the precedence level for an operator token type.
int precedence(TokenType type) {
    switch (type) {
        case TokenType::Power: return 3;
        case TokenType::Star:
        case TokenType::Slash: return 2;
        case TokenType::Plus:
        case TokenType::Minus: return 1;
        default: return 0;
    }
}

// Returns true if the token type is a binary operator (+, -, *, /, ^).
bool isBinaryOperator(TokenType type) {
    return type == TokenType::Plus || type == TokenType::Minus ||
           type == TokenType::Star || type == TokenType::Slash ||
           type == TokenType::Power;
}

// Returns true if the operator is right-associative (only ^).
bool isRightAssociative(TokenType type) {
    return type == TokenType::Power;
}

// ----------------------------------------------------------------------------
// Shunting-Yard: infix (from queue front) -> postfix queue
// ----------------------------------------------------------------------------
// Unary minus is handled via the implicit-zero trick: -x becomes 0 - x,
// which keeps all '-' tokens binary in postfix and avoids needing a distinct
// unary token type. Precedence still works out (e.g. 0 - 3 * 4 = 0 - 12).
std::queue<Token> shuntingYard(std::queue<Token>& tokens,
                               std::unordered_map<std::string, double>& /*symbols*/) {
    std::queue<Token> output;            // postfix (RPN) token stream
    std::stack<Token> opStack;           // LIFO stack of pending operators / '('
    bool expectOperand = true;           // true => next token must be an operand

    while (!tokens.empty() && !isExpressionBoundary(tokens.front())) {
        Token tok = tokens.front();      // peek front
        tokens.pop();                    // consume it

        if (tok.type == TokenType::Number) {
            output.push(tok);
            expectOperand = false;
        } else if (tok.type == TokenType::Identifier) {
            output.push(tok);
            expectOperand = false;
        } else if (tok.type == TokenType::LeftParen) {
            opStack.push(tok);
            expectOperand = true;
        } else if (tok.type == TokenType::RightParen) {
            // Pop operators back to the matching '('
            while (!opStack.empty() && opStack.top().type != TokenType::LeftParen) {
                output.push(opStack.top());
                opStack.pop();
            }
            if (opStack.empty()) {
                compilerError(tok.line, "Mismatched parenthesis: missing '('");
            }
            opStack.pop(); // discard the '('
            expectOperand = false;
        } else if (isBinaryOperator(tok.type)) {
            // Unary minus: -x or -(...)  =>  treat as binary 0 - x.
            // Unary minus binds tighter than * and / (precedence 3) so that
            // 2 * -3 parses as 2 * (0 - 3) = -6, not (2 * 0) - 3 = -3.
            int opPrec = precedence(tok.type);
            if (tok.type == TokenType::Minus && expectOperand) {
                output.push(Token(TokenType::Number, "0", tok.line));
                expectOperand = false; // we just supplied an operand (0)
                opPrec = 3; // unary minus: higher than * and /
            }

            // Pop operators with higher precedence, or equal precedence for
            // left-associative operators. Power (^) is right-associative, so
            // equal precedence does NOT pop (e.g. 2 ^ 3 ^ 2 = 2 ^ (3 ^ 2)).
            while (!opStack.empty() && opStack.top().type != TokenType::LeftParen &&
                   (precedence(opStack.top().type) > opPrec ||
                    (precedence(opStack.top().type) == opPrec &&
                     !isRightAssociative(tok.type)))) {
                output.push(opStack.top());
                opStack.pop();
            }
            opStack.push(tok);
            expectOperand = true; // after an operator we need an operand
        } else {
            compilerError(tok.line, "Unexpected token in expression: '" +
                                    tokenTypeName(tok.type) + "'");
        }
    }

    // Drain remaining operators
    while (!opStack.empty()) {
        if (opStack.top().type == TokenType::LeftParen) {
            compilerError(0, "Mismatched parenthesis: missing ')'");
        }
        output.push(opStack.top());
        opStack.pop();
    }

    return output;
}

// ----------------------------------------------------------------------------
// Evaluate a postfix (RPN) token queue using a value stack.
// ----------------------------------------------------------------------------
double evaluatePostfix(std::queue<Token> postfix,
                       std::unordered_map<std::string, double>& symbols) {
    std::stack<double> valStack; // LIFO stack of intermediate double values

    while (!postfix.empty()) {
        Token tok = postfix.front();
        postfix.pop();

        if (tok.type == TokenType::Number) {
            valStack.push(std::stod(tok.lexeme));
        } else if (tok.type == TokenType::Identifier) {
            auto it = symbols.find(tok.lexeme); // O(1) average hash lookup
            if (it == symbols.end()) {
                compilerError(tok.line, "Undefined variable: '" + tok.lexeme + "'");
            }
            valStack.push(it->second);
        } else if (isBinaryOperator(tok.type)) {
            if (valStack.size() < 2) {
                compilerError(tok.line, "Malformed expression: insufficient operands");
            }
            double b = valStack.top(); valStack.pop();
            double a = valStack.top(); valStack.pop();

            double result = 0.0;
            switch (tok.type) {
                case TokenType::Plus:    result = a + b; break;
                case TokenType::Minus:   result = a - b; break;
                case TokenType::Star:    result = a * b; break;
                case TokenType::Slash: {
                    if (b == 0.0) {
                        compilerError(tok.line, "Division by zero");
                    }
                    result = a / b;
                    break;
                }
                case TokenType::Power:
                    result = std::pow(a, b);
                    break;
                default:
                    compilerError(tok.line, "Unsupported operator");
            }
            valStack.push(result);
        } else {
            compilerError(tok.line, "Unexpected token in postfix: '" +
                                        tokenTypeName(tok.type) + "'");
        }
    }

    if (valStack.empty()) {
        compilerError(0, "Empty expression");
    }
    return valStack.top(); // final result on top of the stack
}

// ----------------------------------------------------------------------------
// evaluateExpression: consume one expression from the queue front (up to a
// boundary, which is left unconsumed) and return its value.
// ----------------------------------------------------------------------------
double evaluateExpression(std::queue<Token>& tokens,
                          std::unordered_map<std::string, double>& symbols) {
    // Skip leading newlines so blank lines don't fail.
    while (!tokens.empty() && tokens.front().type == TokenType::Newline) {
        tokens.pop();
    }

    if (tokens.empty() || isExpressionBoundary(tokens.front())) {
        compilerError(0, "Expected an expression but found none");
    }

    std::queue<Token> postfix = shuntingYard(tokens, symbols);
    return evaluatePostfix(postfix, symbols);
}

// Convenience: skip newline tokens at the front of the queue.
void skipNewlines(std::queue<Token>& tokens) {
    while (!tokens.empty() && tokens.front().type == TokenType::Newline) {
        tokens.pop();
    }
}
// ----------------------------------------------------------------------------
// Comparison helpers
// ----------------------------------------------------------------------------
// Returns true if the token type is a comparison operator (>, <, ==, !=, >=, <=).
bool isComparisonOperator(TokenType type) {
    return type == TokenType::GreaterThan || type == TokenType::LessThan ||
           type == TokenType::EqualEqual || type == TokenType::NotEqual ||
           type == TokenType::GreaterEqual || type == TokenType::LessEqual;
}

// Evaluates a comparison operation and returns the result (true or false).
bool evaluateComparison(TokenType op, double left, double right) {
    switch (op) {
        case TokenType::GreaterThan: return left > right;
        case TokenType::LessThan:    return left < right;
        case TokenType::EqualEqual:  return left == right;
        case TokenType::NotEqual:    return left != right;
        case TokenType::GreaterEqual: return left >= right;
        case TokenType::LessEqual:   return left <= right;
        default:
            compilerError(0, "Unknown comparison operator");
            return false; // unreachable
    }
}
// ----------------------------------------------------------------------------
// main() - Step 2 test harness
// Forward declaration (executeStatement calls executeBlock/skipBlock and vice versa).
void executeStatement(std::queue<Token>& tokens,
                      std::unordered_map<std::string, double>& symbols);

// Skip a { ... } block (used when an if-condition is false).
// Assumes the front token is '{'. Consumes the '{' and discards tokens until
// the matching '}' is found. Tracks brace depth so nested { ... } blocks are
// skipped correctly. Line numbers are tracked via popped tokens for error msgs.
void skipBlock(std::queue<Token>& tokens) {
    // We expect '{' at the front; consume it.
    if (tokens.empty() || tokens.front().type != TokenType::LeftBrace) {
        compilerError(0, "Expected '{' to start block");
    }
    int depth = 1; // one '{' already consumed
    tokens.pop();  // consume the opening '{'

    while (!tokens.empty() && depth > 0) {
        Token t = tokens.front();
        tokens.pop();
        if (t.type == TokenType::LeftBrace) {
            depth++; // nested block opens
        } else if (t.type == TokenType::RightBrace) {
            depth--; // a block closes
        }
        // All other tokens inside a skipped block are discarded.
    }

    if (depth != 0) {
        compilerError(0, "Unclosed block: missing '}'");
    }
}

// Execute statements inside a { ... } block.
// Assumes the front token is '{'. Pops the '{', runs statements until the
// matching '}', then pops the '}'. Newlines between statements are skipped.
// Nested if-statements consume their own { ... } pairs internally, so the
// outer loop only sees the matching closing brace of this block.
void executeBlock(std::queue<Token>& tokens,
                  std::unordered_map<std::string, double>& symbols) {
    if (tokens.empty() || tokens.front().type != TokenType::LeftBrace) {
        compilerError(0, "Expected '{' to start block");
    }
    tokens.pop(); // consume opening '{'

    // Process statements until we hit the matching '}' or EOF.
    while (!tokens.empty()) {
        skipNewlines(tokens);
        if (tokens.empty()) break;
        if (tokens.front().type == TokenType::RightBrace) break; // end of this block
        if (tokens.front().type == TokenType::Eof) break;
        executeStatement(tokens, symbols);
    }

    if (tokens.empty() || tokens.front().type != TokenType::RightBrace) {
        compilerError(0, "Unclosed block: missing '}'");
    }
    tokens.pop(); // consume closing '}'
}

// Process statements until '}', EOF, or queue is empty.
// Used both at the top level and inside { ... } blocks.
void executeStatements(std::queue<Token>& tokens,
                       std::unordered_map<std::string, double>& symbols) {
    while (!tokens.empty()) {
        skipNewlines(tokens);
        if (tokens.empty()) break;
        if (tokens.front().type == TokenType::RightBrace) break; // end of block
        if (tokens.front().type == TokenType::Eof) break;
        executeStatement(tokens, symbols);
    }
}
// Execute a single statement.
// Supported forms:
//   let <identifier> = <expr>        : declare & initialize
//   <identifier> = <expr>            : assignment (must already be declared)
//   input <identifier>               : read a double from std::cin
//   print <expr>                     : evaluate and print
//   if <expr> <comp_op> <expr> { ... }  : conditional (single/multi-line, nested)

// Resolve C-style escape sequences inside a string literal.
// Supports: \n \t \\ \"
std::string unescapeString(const std::string& s) {
    std::string result;
    result.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            switch (s[i + 1]) {
                case 'n':  result += '\n'; ++i; break;
                case 't':  result += '\t'; ++i; break;
                case '\\': result += '\\'; ++i; break;
                case '"':  result += '"';  ++i; break;
                default:   result += s[i]; break;
            }
        } else {
            result += s[i];
        }
    }
    return result;
}

void executeStatement(std::queue<Token>& tokens,
                      std::unordered_map<std::string, double>& symbols) {
    if (tokens.empty()) return;

    Token tok = tokens.front(); // peek
    tokens.pop();               // consume

    // ----------------------------------------------------------------
    // let <identifier> = <expr>
    // ----------------------------------------------------------------
    if (tok.type == TokenType::Let) {
        if (tokens.empty() || tokens.front().type != TokenType::Identifier) {
            compilerError(tok.line, "Expected identifier after 'let'");
        }
        Token idTok = tokens.front();
        tokens.pop();
        std::string varName = idTok.lexeme;

        if (tokens.empty() || tokens.front().type != TokenType::Assign) {
            compilerError(idTok.line, "Expected '=' after identifier in 'let'");
        }
        tokens.pop(); // consume '='

        double value = evaluateExpression(tokens, symbols);
        symbols[varName] = value; // declare/initialize in symbol table (O(1) avg)
        return;
    }

    // ----------------------------------------------------------------
    // <identifier> = <expr>   (assignment to existing variable)
    // ----------------------------------------------------------------
    if (tok.type == TokenType::Identifier) {
        std::string varName = tok.lexeme;
        if (symbols.find(varName) == symbols.end()) {
            compilerError(tok.line, "Undeclared variable: '" + varName + "'");
        }

        if (tokens.empty() || tokens.front().type != TokenType::Assign) {
            compilerError(tok.line, "Expected '=' after identifier");
        }
        tokens.pop(); // consume '='

        double value = evaluateExpression(tokens, symbols);
        symbols[varName] = value; // update existing variable
        return;
    }

    // ----------------------------------------------------------------
    // input <identifier>
    // ----------------------------------------------------------------
    if (tok.type == TokenType::Input) {
        if (tokens.empty() || tokens.front().type != TokenType::Identifier) {
            compilerError(tok.line, "Expected identifier after 'input'");
        }
        Token idTok = tokens.front();
        tokens.pop();
        std::string varName = idTok.lexeme;

        double val = 0.0;
        if (!(std::cin >> val)) {
            compilerError(idTok.line, "Invalid input for variable '" + varName + "'");
        }
        symbols[varName] = val;
        return;
    }

    // ----------------------------------------------------------------
    // print <string> | print <expr>
    // ----------------------------------------------------------------
    if (tok.type == TokenType::Print) {
        // String literal: print raw content (with escape sequences resolved).
        if (!tokens.empty() && tokens.front().type == TokenType::String) {
            Token strTok = tokens.front();
            tokens.pop();
            std::cout << unescapeString(strTok.lexeme);
        } else {
            double value = evaluateExpression(tokens, symbols);
            std::cout << value;
        }
        return;
    }

    // ----------------------------------------------------------------
    // if <left_expr> <comp_op> <right_expr> { <statements...> }
    // ----------------------------------------------------------------
    if (tok.type == TokenType::If) {
        // Left operand of the comparison (stops at comparison operator).
        double left = evaluateExpression(tokens, symbols);

        // Expect a comparison operator.
        if (tokens.empty() || !isComparisonOperator(tokens.front().type)) {
            compilerError(tok.line, "Expected comparison operator in 'if'");
        }
        Token compTok = tokens.front();
        tokens.pop();

        // Right operand (stops at newline / '{' / '}' / EOF / another comp op).
        double right = evaluateExpression(tokens, symbols);

        // Evaluate the condition.
        bool cond = evaluateComparison(compTok.type, left, right);

        // Skip newlines, then expect the opening '{' of the block.
        skipNewlines(tokens);
        if (tokens.empty() || tokens.front().type != TokenType::LeftBrace) {
            compilerError(tok.line, "Expected '{' after 'if' condition");
        }

        if (cond) {
            executeBlock(tokens, symbols);   // run the block's statements
        } else {
            skipBlock(tokens);               // discard the block's tokens
        }
        return;
    }

    // ----------------------------------------------------------------
    compilerError(tok.line, "Unexpected statement: '" +
                                tokenTypeName(tok.type) + "'");
}

// ----------------------------------------------------------------------------
// main() - Step 4: entry point
// ----------------------------------------------------------------------------
// If a file path is provided via command-line argument (./mini_lang script.txt),
// it reads and runs the file. Otherwise, it runs a comprehensive built-in
// sample program demonstrating let, reassignment, operator precedence, input,
// if blocks, and print.
int main(int argc, char* argv[]) {
    std::unordered_map<std::string, double> symbolTable; // variable store

    std::string source;

    if (argc > 1) {
        // File mode: read script from command-line argument.
        std::ifstream file(argv[1]);
        if (!file) {
            compilerError(0, "Cannot open file: '" + std::string(argv[1]) + "'");
        }
        std::stringstream buffer;
        buffer << file.rdbuf();
        source = buffer.str();
    } else {
        // Built-in demo program (no file argument).
        // Demonstrates: let, reassignment, operator precedence, input,
        // if blocks, and print.
        source = R"DEMO(
let x = 10
let y = 3 * x + 2
print y

let z = 2 + 3 * (4 - 1)
print z

x = 100
print x

input n
print n

if n > 0 {
    print n
}

if n == 42 {
    print n
}
)DEMO";
    }

    try {
        Lexer lexer(source);
        std::queue<Token> tokens = lexer.tokenize();
        validateBrackets(tokens); // Step 1: validate (queue preserved)
        executeStatements(tokens, symbolTable); // Step 3: execute
    } catch (...) {
        // compilerError calls std::exit(1), so we never get here normally.
        std::cout << "  [RUNTIME ERROR]\n";
    }

    return 0;
}