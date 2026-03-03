#include "c_codegen.h"
#include <algorithm>
#include <cassert>
#include <iomanip>
#include <sstream>

namespace nyx {

// ═══════════════════════════════════════════════════════════════════════════
// Construction
// ═══════════════════════════════════════════════════════════════════════════

CCodeGenerator::CCodeGenerator() {
    activeStream_ = &output_;
}

// ═══════════════════════════════════════════════════════════════════════════
// Top-level entry point
// ═══════════════════════════════════════════════════════════════════════════

std::string CCodeGenerator::generate(Program& program) {
    generatePreamble();

    // ── First pass: emit struct / enum definitions ──────────────────────
    for (auto& stmt : program.statements) {
        if (auto* s = dynamic_cast<StructDecl*>(stmt.get())) {
            StreamGuard guard(*this, structDefs_);
            s->accept(*this);
        } else if (auto* e = dynamic_cast<EnumDecl*>(stmt.get())) {
            StreamGuard guard(*this, structDefs_);
            e->accept(*this);
        } else if (auto* ta = dynamic_cast<TypeAliasDecl*>(stmt.get())) {
            StreamGuard guard(*this, structDefs_);
            ta->accept(*this);
        } else if (auto* c = dynamic_cast<ConstDecl*>(stmt.get())) {
            StreamGuard guard(*this, structDefs_);
            c->accept(*this);
        }
    }

    // ── Emit forward declarations for functions ─────────────────────────
    for (auto& stmt : program.statements) {
        if (auto* fn = dynamic_cast<FunctionDecl*>(stmt.get())) {
            // Forward declaration
            std::string retType = mapType(fn->returnType.get());
            forwardDecls_ << retType << " " << sanitizeName(fn->name) << "(";
            for (size_t i = 0; i < fn->params.size(); ++i) {
                if (i > 0) forwardDecls_ << ", ";
                forwardDecls_ << mapType(fn->params[i].type.get())
                              << " " << sanitizeName(fn->params[i].name);
            }
            if (fn->params.empty()) forwardDecls_ << "void";
            forwardDecls_ << ");\n";
        }
    }

    // ── Emit impl forward declarations ──────────────────────────────────
    for (auto& stmt : program.statements) {
        if (auto* impl = dynamic_cast<ImplDecl*>(stmt.get())) {
            std::string targetName;
            if (auto* st = dynamic_cast<SimpleType*>(impl->targetType.get())) {
                targetName = st->name;
            }
            for (auto& method : impl->methods) {
                std::string retType = mapType(method->returnType.get());
                forwardDecls_ << retType << " " << targetName << "_"
                              << sanitizeName(method->name) << "(";
                bool first = true;
                for (size_t i = 0; i < method->params.size(); ++i) {
                    if (!first) forwardDecls_ << ", ";
                    first = false;
                    std::string pName = method->params[i].name;
                    if (pName == "self") {
                        forwardDecls_ << targetName << " " << sanitizeName(pName);
                    } else {
                        forwardDecls_ << mapType(method->params[i].type.get())
                                      << " " << sanitizeName(pName);
                    }
                }
                if (method->params.empty()) forwardDecls_ << "void";
                forwardDecls_ << ");\n";
            }
        }
    }

    // ── Second pass: emit function definitions ──────────────────────────
    for (auto& stmt : program.statements) {
        if (auto* fn = dynamic_cast<FunctionDecl*>(stmt.get())) {
            StreamGuard guard(*this, funcDefs_);
            fn->accept(*this);
        } else if (auto* impl = dynamic_cast<ImplDecl*>(stmt.get())) {
            StreamGuard guard(*this, funcDefs_);
            impl->accept(*this);
        } else if (auto* mod = dynamic_cast<ModuleDecl*>(stmt.get())) {
            StreamGuard guard(*this, funcDefs_);
            mod->accept(*this);
        }
    }

    // ── Emit main() with top-level non-declaration statements ───────────
    {
        StreamGuard guard(*this, output_);
        emitLine("int main(int argc, char** argv) {");
        indentLevel_++;
        for (auto& stmt : program.statements) {
            if (dynamic_cast<FunctionDecl*>(stmt.get()) ||
                dynamic_cast<StructDecl*>(stmt.get()) ||
                dynamic_cast<EnumDecl*>(stmt.get()) ||
                dynamic_cast<TraitDecl*>(stmt.get()) ||
                dynamic_cast<ImplDecl*>(stmt.get()) ||
                dynamic_cast<TypeAliasDecl*>(stmt.get()) ||
                dynamic_cast<ModuleDecl*>(stmt.get()) ||
                dynamic_cast<UseDecl*>(stmt.get()) ||
                dynamic_cast<ConstDecl*>(stmt.get())) {
                continue;
            }
            stmt->accept(*this);
        }
        emitIndented("return 0;");
        indentLevel_--;
        emitLine("}");
    }

    // ── Combine all sections ────────────────────────────────────────────
    std::string result;
    result += preamble_.str();
    result += "\n";
    std::string fwd = forwardDecls_.str();
    if (!fwd.empty()) {
        result += "/* === Forward Declarations === */\n";
        result += fwd;
        result += "\n";
    }
    std::string structs = structDefs_.str();
    if (!structs.empty()) {
        result += "/* === Type Definitions === */\n";
        result += structs;
        result += "\n";
    }
    std::string funcs = funcDefs_.str();
    if (!funcs.empty()) {
        result += "/* === Function Definitions === */\n";
        result += funcs;
        result += "\n";
    }
    result += "/* === Entry Point === */\n";
    result += output_.str();

    return result;
}

// ═══════════════════════════════════════════════════════════════════════════
// Runtime preamble
// ═══════════════════════════════════════════════════════════════════════════

void CCodeGenerator::generatePreamble() {
    preamble_ << R"(/* Generated by Nyx Compiler */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

/* === Nyx Runtime === */

/* String type */
typedef struct NyxString {
    char* data;
    int64_t length;
    int64_t refcount;
} NyxString;

NyxString* nyx_string_new(const char* s) {
    NyxString* str = (NyxString*)malloc(sizeof(NyxString));
    str->length = (int64_t)strlen(s);
    str->data = (char*)malloc((size_t)(str->length + 1));
    strcpy(str->data, s);
    str->refcount = 1;
    return str;
}

NyxString* nyx_string_concat(NyxString* a, NyxString* b) {
    NyxString* str = (NyxString*)malloc(sizeof(NyxString));
    str->length = a->length + b->length;
    str->data = (char*)malloc((size_t)(str->length + 1));
    strcpy(str->data, a->data);
    strcat(str->data, b->data);
    str->refcount = 1;
    return str;
}

void nyx_string_free(NyxString* s) {
    if (s && --s->refcount <= 0) {
        free(s->data);
        free(s);
    }
}

NyxString* nyx_string_retain(NyxString* s) {
    if (s) s->refcount++;
    return s;
}

bool nyx_string_equals(NyxString* a, NyxString* b) {
    if (a == b) return true;
    if (!a || !b) return false;
    return strcmp(a->data, b->data) == 0;
}

int64_t nyx_string_length(NyxString* s) {
    return s ? s->length : 0;
}

/* Array type */
typedef struct NyxArray {
    void** data;
    int64_t length;
    int64_t capacity;
    int64_t refcount;
} NyxArray;

NyxArray* nyx_array_new(int64_t capacity) {
    NyxArray* arr = (NyxArray*)malloc(sizeof(NyxArray));
    arr->capacity = capacity > 0 ? capacity : 8;
    arr->data = (void**)malloc(sizeof(void*) * (size_t)arr->capacity);
    arr->length = 0;
    arr->refcount = 1;
    return arr;
}

void nyx_array_push(NyxArray* arr, void* value) {
    if (arr->length >= arr->capacity) {
        arr->capacity *= 2;
        arr->data = (void**)realloc(arr->data, sizeof(void*) * (size_t)arr->capacity);
    }
    arr->data[arr->length++] = value;
}

void* nyx_array_get(NyxArray* arr, int64_t index) {
    if (index < 0 || index >= arr->length) {
        fprintf(stderr, "Runtime error: array index %lld out of bounds (length %lld)\n",
                (long long)index, (long long)arr->length);
        exit(1);
    }
    return arr->data[index];
}

void nyx_array_set(NyxArray* arr, int64_t index, void* value) {
    if (index < 0 || index >= arr->length) {
        fprintf(stderr, "Runtime error: array index %lld out of bounds (length %lld)\n",
                (long long)index, (long long)arr->length);
        exit(1);
    }
    arr->data[index] = value;
}

void nyx_array_free(NyxArray* arr) {
    if (arr && --arr->refcount <= 0) {
        free(arr->data);
        free(arr);
    }
}

/* Built-in print functions */
void nyx_println_str(NyxString* s) { printf("%s\n", s ? s->data : "nil"); }
void nyx_println_int(int64_t v) { printf("%lld\n", (long long)v); }
void nyx_println_float(double v) { printf("%g\n", v); }
void nyx_println_bool(bool v) { printf("%s\n", v ? "true" : "false"); }
void nyx_println_char(char v) { printf("%c\n", v); }

void nyx_print_str(NyxString* s) { printf("%s", s ? s->data : "nil"); }
void nyx_print_int(int64_t v) { printf("%lld", (long long)v); }
void nyx_print_float(double v) { printf("%g", v); }
void nyx_print_bool(bool v) { printf("%s", v ? "true" : "false"); }
void nyx_print_char(char v) { printf("%c", v); }

/* Conversion functions */
NyxString* nyx_int_to_string(int64_t v) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%lld", (long long)v);
    return nyx_string_new(buf);
}

NyxString* nyx_float_to_string(double v) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%g", v);
    return nyx_string_new(buf);
}

NyxString* nyx_bool_to_string(bool v) {
    return nyx_string_new(v ? "true" : "false");
}

NyxString* nyx_char_to_string(char v) {
    char buf[2] = {v, '\0'};
    return nyx_string_new(buf);
}

int64_t nyx_string_to_int(NyxString* s) {
    return s ? atoll(s->data) : 0;
}

double nyx_string_to_float(NyxString* s) {
    return s ? atof(s->data) : 0.0;
}

/* I/O functions */
NyxString* nyx_readLine(void) {
    char buf[4096];
    if (fgets(buf, sizeof(buf), stdin)) {
        size_t len = strlen(buf);
        if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
        return nyx_string_new(buf);
    }
    return nyx_string_new("");
}

/* Math helpers */
int64_t nyx_abs_int(int64_t v) { return v < 0 ? -v : v; }
double nyx_abs_float(double v) { return v < 0.0 ? -v : v; }
int64_t nyx_min_int(int64_t a, int64_t b) { return a < b ? a : b; }
int64_t nyx_max_int(int64_t a, int64_t b) { return a > b ? a : b; }
double nyx_min_float(double a, double b) { return a < b ? a : b; }
double nyx_max_float(double a, double b) { return a > b ? a : b; }
int64_t nyx_pow_int(int64_t base, int64_t exp) {
    int64_t result = 1;
    for (int64_t i = 0; i < exp; i++) result *= base;
    return result;
}

)";
}

// ═══════════════════════════════════════════════════════════════════════════
// Helper methods
// ═══════════════════════════════════════════════════════════════════════════

void CCodeGenerator::indent() {
    for (int i = 0; i < indentLevel_; ++i)
        *activeStream_ << "    ";
}

void CCodeGenerator::emit(const std::string& code) {
    *activeStream_ << code;
}

void CCodeGenerator::emitLine(const std::string& code) {
    *activeStream_ << code << "\n";
}

void CCodeGenerator::emitIndented(const std::string& code) {
    indent();
    *activeStream_ << code << "\n";
}

std::string CCodeGenerator::freshTemp() {
    return "__nyx_tmp_" + std::to_string(tempVarCounter_++);
}

std::string CCodeGenerator::generateExpr(Expr& expr) {
    bool prevInExpr = inExpression_;
    inExpression_ = true;
    expr.accept(*this);
    inExpression_ = prevInExpr;
    return lastExpr_;
}

std::string CCodeGenerator::patternToName(Pattern* pat) {
    if (auto* id = dynamic_cast<IdentifierPattern*>(pat)) {
        return sanitizeName(id->name);
    }
    if (dynamic_cast<WildcardPattern*>(pat)) {
        return freshTemp();
    }
    // For complex patterns, generate a temp name
    return freshTemp();
}

// ═══════════════════════════════════════════════════════════════════════════
// Type mapping
// ═══════════════════════════════════════════════════════════════════════════

std::string CCodeGenerator::mapType(TypeAnnotation* type) {
    if (!type) return "int64_t";  // Default to int if no type annotation

    if (auto* simple = dynamic_cast<SimpleType*>(type)) {
        return mapSimpleType(simple->name);
    }
    if (dynamic_cast<ArrayType*>(type)) {
        return "NyxArray*";
    }
    if (dynamic_cast<TupleType*>(type)) {
        // Generate an anonymous struct type — for simplicity use void*
        // A real implementation would generate named tuple structs
        return "void*";
    }
    if (auto* opt = dynamic_cast<OptionalType*>(type)) {
        // For pointer types, NULL represents none
        std::string inner = mapType(opt->innerType.get());
        if (inner.back() == '*') return inner;  // Already a pointer
        return inner;  // Simplified: optional of value types not fully supported
    }
    if (auto* fn = dynamic_cast<FunctionType*>(type)) {
        std::string ret = mapType(fn->returnType.get());
        std::string params;
        for (size_t i = 0; i < fn->paramTypes.size(); ++i) {
            if (i > 0) params += ", ";
            params += mapType(fn->paramTypes[i].get());
        }
        if (fn->paramTypes.empty()) params = "void";
        return ret + " (*)" + "(" + params + ")";
    }
    if (auto* gen = dynamic_cast<GenericType*>(type)) {
        // For generic types, just use the base name
        return mapSimpleType(gen->name);
    }
    return "void*";  // Fallback
}

std::string CCodeGenerator::mapSimpleType(const std::string& name) {
    // Check type aliases first
    auto it = typeAliases_.find(name);
    if (it != typeAliases_.end()) return it->second;

    if (name == "int" || name == "Int") return "int64_t";
    if (name == "float" || name == "Float") return "double";
    if (name == "bool" || name == "Bool") return "bool";
    if (name == "string" || name == "String") return "NyxString*";
    if (name == "char" || name == "Char") return "char";
    if (name == "void" || name == "Void") return "void";
    if (name == "Self") return currentImplTarget_.empty() ? "void*" : currentImplTarget_;
    return name;  // User-defined type (struct, enum, etc.)
}

// ═══════════════════════════════════════════════════════════════════════════
// Operator mapping
// ═══════════════════════════════════════════════════════════════════════════

std::string CCodeGenerator::operatorToC(TokenType op) {
    switch (op) {
        case TokenType::Plus:         return "+";
        case TokenType::Minus:        return "-";
        case TokenType::Star:         return "*";
        case TokenType::Slash:        return "/";
        case TokenType::Percent:      return "%";
        case TokenType::Ampersand:    return "&";
        case TokenType::Pipe:         return "|";
        case TokenType::Caret:        return "^";
        case TokenType::ShiftLeft:    return "<<";
        case TokenType::ShiftRight:   return ">>";
        case TokenType::EqualEqual:   return "==";
        case TokenType::BangEqual:    return "!=";
        case TokenType::Less:         return "<";
        case TokenType::LessEqual:    return "<=";
        case TokenType::Greater:      return ">";
        case TokenType::GreaterEqual: return ">=";
        case TokenType::KwAnd:        return "&&";
        case TokenType::KwOr:         return "||";
        case TokenType::KwNot:        return "!";
        case TokenType::Bang:         return "!";
        case TokenType::Tilde:        return "~";
        default:                      return "/* unknown op */";
    }
}

std::string CCodeGenerator::compoundOperatorToC(TokenType op) {
    switch (op) {
        case TokenType::PlusEqual:       return "+=";
        case TokenType::MinusEqual:      return "-=";
        case TokenType::StarEqual:       return "*=";
        case TokenType::SlashEqual:      return "/=";
        case TokenType::PercentEqual:    return "%=";
        case TokenType::AmpersandEqual:  return "&=";
        case TokenType::PipeEqual:       return "|=";
        case TokenType::CaretEqual:      return "^=";
        case TokenType::ShiftLeftEqual:  return "<<=";
        case TokenType::ShiftRightEqual: return ">>=";
        default:                         return "/* unknown compound op */";
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// Name sanitization
// ═══════════════════════════════════════════════════════════════════════════

std::string CCodeGenerator::sanitizeName(const std::string& name) {
    static const std::unordered_set<std::string> cReserved = {
        "auto", "break", "case", "char", "const", "continue", "default", "do",
        "double", "else", "enum", "extern", "float", "for", "goto", "if",
        "int", "long", "register", "return", "short", "signed", "sizeof", "static",
        "struct", "switch", "typedef", "union", "unsigned", "void", "volatile", "while",
        "inline", "restrict", "_Bool", "_Complex", "_Imaginary",
        "main", "printf", "scanf", "malloc", "free", "strlen", "strcmp",
        "true", "false", "NULL", "bool", "int64_t", "uint64_t",
        "stdin", "stdout", "stderr", "exit", "abort"
    };
    if (cReserved.count(name)) return "nyx_" + name;

    // Replace :: with _ for qualified names
    std::string result = name;
    size_t pos = 0;
    while ((pos = result.find("::", pos)) != std::string::npos) {
        result.replace(pos, 2, "_");
    }
    return result;
}

std::string CCodeGenerator::escapeString(const std::string& str) {
    std::string result;
    result.reserve(str.size() + 8);
    for (char c : str) {
        switch (c) {
            case '\\': result += "\\\\"; break;
            case '"':  result += "\\\""; break;
            case '\n': result += "\\n";  break;
            case '\r': result += "\\r";  break;
            case '\t': result += "\\t";  break;
            case '\0': result += "\\0";  break;
            case '\a': result += "\\a";  break;
            case '\b': result += "\\b";  break;
            case '\f': result += "\\f";  break;
            case '\v': result += "\\v";  break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\x%02x", static_cast<unsigned char>(c));
                    result += buf;
                } else {
                    result += c;
                }
                break;
        }
    }
    return result;
}

std::string CCodeGenerator::escapeChar(char c) {
    switch (c) {
        case '\\': return "\\\\";
        case '\'': return "\\'";
        case '\n': return "\\n";
        case '\r': return "\\r";
        case '\t': return "\\t";
        case '\0': return "\\0";
        default:   return std::string(1, c);
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// Expression visitors
// ═══════════════════════════════════════════════════════════════════════════

void CCodeGenerator::visit(NumberLiteral& node) {
    lastExpr_ = "((int64_t)" + std::to_string(node.value) + "LL)";
}

void CCodeGenerator::visit(FloatLiteral& node) {
    std::ostringstream oss;
    oss << std::setprecision(17) << node.value;
    std::string repr = oss.str();
    // Ensure it has a decimal point
    if (repr.find('.') == std::string::npos && repr.find('e') == std::string::npos) {
        repr += ".0";
    }
    lastExpr_ = "((double)" + repr + ")";
}

void CCodeGenerator::visit(BoolLiteral& node) {
    lastExpr_ = node.value ? "true" : "false";
}

void CCodeGenerator::visit(StringLiteral& node) {
    lastExpr_ = "nyx_string_new(\"" + escapeString(node.value) + "\")";
}

void CCodeGenerator::visit(CharLiteral& node) {
    lastExpr_ = "'" + escapeChar(node.value) + "'";
}

void CCodeGenerator::visit(NilLiteral& node) {
    (void)node;
    lastExpr_ = "NULL";
}

void CCodeGenerator::visit(IdentifierExpr& node) {
    lastExpr_ = sanitizeName(node.name);
}

void CCodeGenerator::visit(BinaryExpr& node) {
    std::string left = generateExpr(*node.left);
    std::string right = generateExpr(*node.right);

    // Special case: string concatenation with +
    if (node.op == TokenType::Plus) {
        // Heuristic: if either side looks like a string expression
        // (contains nyx_string_new or is a NyxString* variable),
        // use nyx_string_concat. This is a best-effort approach without
        // full type information.
        bool leftIsString = (left.find("nyx_string_new") != std::string::npos ||
                             left.find("nyx_string_concat") != std::string::npos);
        bool rightIsString = (right.find("nyx_string_new") != std::string::npos ||
                              right.find("nyx_string_concat") != std::string::npos);
        if (leftIsString || rightIsString) {
            lastExpr_ = "nyx_string_concat(" + left + ", " + right + ")";
            return;
        }
    }

    // Special case: string equality with ==
    if (node.op == TokenType::EqualEqual) {
        bool leftIsString = (left.find("nyx_string_new") != std::string::npos ||
                             left.find("nyx_string_concat") != std::string::npos);
        bool rightIsString = (right.find("nyx_string_new") != std::string::npos ||
                              right.find("nyx_string_concat") != std::string::npos);
        if (leftIsString || rightIsString) {
            lastExpr_ = "nyx_string_equals(" + left + ", " + right + ")";
            return;
        }
    }

    // Special case: string inequality with !=
    if (node.op == TokenType::BangEqual) {
        bool leftIsString = (left.find("nyx_string_new") != std::string::npos ||
                             left.find("nyx_string_concat") != std::string::npos);
        bool rightIsString = (right.find("nyx_string_new") != std::string::npos ||
                              right.find("nyx_string_concat") != std::string::npos);
        if (leftIsString || rightIsString) {
            lastExpr_ = "(!nyx_string_equals(" + left + ", " + right + "))";
            return;
        }
    }

    // Special case: null coalescing ??
    if (node.op == TokenType::DoubleQuestion) {
        lastExpr_ = "((" + left + ") ? (" + left + ") : (" + right + "))";
        return;
    }

    std::string op = operatorToC(node.op);
    lastExpr_ = "((" + left + ") " + op + " (" + right + "))";
}

void CCodeGenerator::visit(UnaryExpr& node) {
    std::string operand = generateExpr(*node.operand);

    if (node.isPrefix) {
        std::string op;
        switch (node.op) {
            case TokenType::Minus: op = "-"; break;
            case TokenType::Bang:  op = "!"; break;
            case TokenType::KwNot: op = "!"; break;
            case TokenType::Tilde: op = "~"; break;
            default: op = operatorToC(node.op); break;
        }
        lastExpr_ = "(" + op + "(" + operand + "))";
    } else {
        // Postfix operators (future use)
        lastExpr_ = "((" + operand + "))";
    }
}

void CCodeGenerator::visit(CallExpr& node) {
    // Get the callee name
    std::string callee = generateExpr(*node.callee);

    // Generate arguments
    std::vector<std::string> args;
    for (auto& arg : node.arguments) {
        args.push_back(generateExpr(*arg));
    }

    // ── Special handling for built-in functions ─────────────────────────

    if (callee == "println") {
        if (args.empty()) {
            lastExpr_ = "printf(\"\\n\")";
        } else if (args.size() == 1) {
            // Use _Generic to dispatch to the right println variant
            // For simplicity, generate a printf with format detection
            lastExpr_ = "nyx_println_int(" + args[0] + ")";
            // Heuristic: detect string expressions
            if (args[0].find("nyx_string_new") != std::string::npos ||
                args[0].find("nyx_string_concat") != std::string::npos ||
                args[0].find("nyx_readLine") != std::string::npos) {
                lastExpr_ = "nyx_println_str(" + args[0] + ")";
            } else if (args[0] == "true" || args[0] == "false" ||
                       args[0].find("&&") != std::string::npos ||
                       args[0].find("||") != std::string::npos ||
                       args[0].find("nyx_string_equals") != std::string::npos) {
                lastExpr_ = "nyx_println_bool(" + args[0] + ")";
            } else if (args[0].find("((double)") != std::string::npos) {
                lastExpr_ = "nyx_println_float(" + args[0] + ")";
            } else if (args[0].find("'") == 0) {
                lastExpr_ = "nyx_println_char(" + args[0] + ")";
            }
        } else {
            // Multiple args: print each separated by space
            std::string code = "do { ";
            for (size_t i = 0; i < args.size(); ++i) {
                if (i > 0) code += "printf(\" \"); ";
                code += "nyx_print_int(" + args[i] + "); ";
            }
            code += "printf(\"\\n\"); } while(0)";
            lastExpr_ = code;
        }
        return;
    }

    if (callee == "print") {
        if (args.empty()) {
            lastExpr_ = "((void)0)";
        } else if (args.size() == 1) {
            lastExpr_ = "nyx_print_int(" + args[0] + ")";
            if (args[0].find("nyx_string_new") != std::string::npos ||
                args[0].find("nyx_string_concat") != std::string::npos ||
                args[0].find("nyx_readLine") != std::string::npos) {
                lastExpr_ = "nyx_print_str(" + args[0] + ")";
            } else if (args[0] == "true" || args[0] == "false") {
                lastExpr_ = "nyx_print_bool(" + args[0] + ")";
            } else if (args[0].find("((double)") != std::string::npos) {
                lastExpr_ = "nyx_print_float(" + args[0] + ")";
            } else if (args[0].find("'") == 0) {
                lastExpr_ = "nyx_print_char(" + args[0] + ")";
            }
        } else {
            std::string code = "do { ";
            for (size_t i = 0; i < args.size(); ++i) {
                code += "nyx_print_int(" + args[i] + "); ";
            }
            code += "} while(0)";
            lastExpr_ = code;
        }
        return;
    }

    if (callee == "readLine" || callee == "read_line") {
        lastExpr_ = "nyx_readLine()";
        return;
    }

    if (callee == "len" && args.size() == 1) {
        // Could be string or array length
        if (args[0].find("nyx_string") != std::string::npos) {
            lastExpr_ = "nyx_string_length(" + args[0] + ")";
        } else {
            lastExpr_ = "((" + args[0] + ")->length)";
        }
        return;
    }

    if (callee == "abs" && args.size() == 1) {
        lastExpr_ = "nyx_abs_int(" + args[0] + ")";
        return;
    }

    if (callee == "min" && args.size() == 2) {
        lastExpr_ = "nyx_min_int(" + args[0] + ", " + args[1] + ")";
        return;
    }

    if (callee == "max" && args.size() == 2) {
        lastExpr_ = "nyx_max_int(" + args[0] + ", " + args[1] + ")";
        return;
    }

    if (callee == "toString" && args.size() == 1) {
        lastExpr_ = "nyx_int_to_string(" + args[0] + ")";
        return;
    }

    if (callee == "parseInt" && args.size() == 1) {
        lastExpr_ = "nyx_string_to_int(" + args[0] + ")";
        return;
    }

    if (callee == "parseFloat" && args.size() == 1) {
        lastExpr_ = "nyx_string_to_float(" + args[0] + ")";
        return;
    }

    // Check if callee is a known struct constructor
    if (declaredStructs_.count(callee)) {
        // Struct constructor call: StructName(args...) → StructName_new(args...)
        std::string call = callee + "_new(";
        for (size_t i = 0; i < args.size(); ++i) {
            if (i > 0) call += ", ";
            call += args[i];
        }
        call += ")";
        lastExpr_ = call;
        return;
    }

    // Check if callee is a known enum variant constructor (Name::Variant)
    // This is handled via sanitizeName converting :: to _

    // Normal function call
    std::string call = sanitizeName(callee) + "(";
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) call += ", ";
        call += args[i];
    }
    call += ")";
    lastExpr_ = call;
}

void CCodeGenerator::visit(IndexExpr& node) {
    std::string obj = generateExpr(*node.object);
    std::string idx = generateExpr(*node.index);
    // For arrays, use nyx_array_get
    lastExpr_ = "nyx_array_get(" + obj + ", " + idx + ")";
}

void CCodeGenerator::visit(MemberAccessExpr& node) {
    std::string obj = generateExpr(*node.object);
    lastExpr_ = obj + "." + sanitizeName(node.member);
}

void CCodeGenerator::visit(MethodCallExpr& node) {
    std::string obj = generateExpr(*node.object);

    // Generate arguments
    std::vector<std::string> args;
    for (auto& arg : node.arguments) {
        args.push_back(generateExpr(*arg));
    }

    // Built-in method handling
    if (node.method == "len" || node.method == "length") {
        lastExpr_ = "((" + obj + ")->length)";
        return;
    }
    if (node.method == "push" && args.size() == 1) {
        lastExpr_ = "nyx_array_push(" + obj + ", (void*)(intptr_t)(" + args[0] + "))";
        return;
    }
    if (node.method == "to_string" || node.method == "toString") {
        lastExpr_ = "nyx_int_to_string((int64_t)(" + obj + "))";
        return;
    }

    // For struct methods: try TypeName_method(obj, args...)
    // Since we don't have type info, generate a best-effort call
    // If the object is a known struct type, we'd prefix with the type name
    std::string call = sanitizeName(node.method) + "(" + obj;
    for (auto& arg : args) {
        call += ", " + arg;
    }
    call += ")";
    lastExpr_ = call;
}

void CCodeGenerator::visit(AssignExpr& node) {
    std::string target = generateExpr(*node.target);
    std::string value = generateExpr(*node.value);
    lastExpr_ = "(" + target + " = " + value + ")";
}

void CCodeGenerator::visit(CompoundAssignExpr& node) {
    std::string target = generateExpr(*node.target);
    std::string value = generateExpr(*node.value);
    std::string op = compoundOperatorToC(node.op);
    lastExpr_ = "(" + target + " " + op + " " + value + ")";
}

void CCodeGenerator::visit(ArrayLiteral& node) {
    // Generate a temporary array
    std::string tmp = freshTemp();
    std::string size = std::to_string(node.elements.size());

    // We need to emit setup code before the expression
    // For now, generate an inline compound expression using GCC extension
    // or generate a helper. Use a do-expression pattern:
    std::string code = "({NyxArray* " + tmp + " = nyx_array_new(" + size + "); ";
    for (auto& elem : node.elements) {
        std::string val = generateExpr(*elem);
        code += "nyx_array_push(" + tmp + ", (void*)(intptr_t)(" + val + ")); ";
    }
    code += tmp + ";})";
    lastExpr_ = code;
}

void CCodeGenerator::visit(MapLiteral& node) {
    (void)node;
    // Maps are not directly supported in the C runtime yet
    // Generate a stub comment
    lastExpr_ = "NULL /* map literal not yet supported */";
}

void CCodeGenerator::visit(TupleLiteral& node) {
    // For tuples, generate an anonymous struct using GCC compound literal
    if (node.elements.empty()) {
        lastExpr_ = "((void)0)";
        return;
    }

    // Generate as a compound literal with a struct
    std::string tmp = freshTemp();
    std::string code = "({struct " + tmp + " {";
    for (size_t i = 0; i < node.elements.size(); ++i) {
        code += " int64_t _" + std::to_string(i) + ";";
    }
    code += " }; struct " + tmp + " __val = {";
    for (size_t i = 0; i < node.elements.size(); ++i) {
        if (i > 0) code += ", ";
        code += generateExpr(*node.elements[i]);
    }
    code += "}; __val;})";
    lastExpr_ = code;
}

void CCodeGenerator::visit(StructLiteral& node) {
    std::string name = sanitizeName(node.name);
    std::string tmp = freshTemp();

    std::string code = "({" + name + " " + tmp + "; ";
    for (auto& [fieldName, fieldExpr] : node.fields) {
        std::string val = generateExpr(*fieldExpr);
        code += tmp + "." + sanitizeName(fieldName) + " = " + val + "; ";
    }
    code += tmp + ";})";
    lastExpr_ = code;
}

void CCodeGenerator::visit(LambdaExpr& node) {
    (void)node;
    // C doesn't have closures. Generate a function pointer stub.
    // For a real implementation, we'd hoist the lambda to a top-level function.
    lastExpr_ = "NULL /* lambda not yet supported in C codegen */";
}

void CCodeGenerator::visit(PipeExpr& node) {
    // x |> f  →  f(x)
    std::string left = generateExpr(*node.left);

    // The right side should be a function (or partial application)
    // For a simple case: right is an identifier → call it with left as arg
    if (auto* id = dynamic_cast<IdentifierExpr*>(node.right.get())) {
        lastExpr_ = sanitizeName(id->name) + "(" + left + ")";
        return;
    }
    if (auto* call = dynamic_cast<CallExpr*>(node.right.get())) {
        // f(args...) → f(left, args...)
        std::string callee = generateExpr(*call->callee);
        std::string code = callee + "(" + left;
        for (auto& arg : call->arguments) {
            code += ", " + generateExpr(*arg);
        }
        code += ")";
        lastExpr_ = code;
        return;
    }

    std::string right = generateExpr(*node.right);
    lastExpr_ = right + "(" + left + ")";
}

void CCodeGenerator::visit(IfExpr& node) {
    std::string cond = generateExpr(*node.condition);

    if (inExpression_ && node.elseBranch) {
        // Use ternary for simple expression-level if/else
        std::string thenCode = generateExpr(*node.thenBranch);
        std::string elseCode = generateExpr(*node.elseBranch);
        lastExpr_ = "((" + cond + ") ? (" + thenCode + ") : (" + elseCode + "))";
    } else {
        // Statement-level if
        // When used as an expression but we can't use ternary, use GCC statement expr
        if (inExpression_) {
            std::string tmp = freshTemp();
            std::string code = "({int64_t " + tmp + "; if (" + cond + ") { " +
                               tmp + " = " + generateExpr(*node.thenBranch) + "; }";
            if (node.elseBranch) {
                code += " else { " + tmp + " = " + generateExpr(*node.elseBranch) + "; }";
            } else {
                code += " else { " + tmp + " = 0; }";
            }
            code += " " + tmp + ";})";
            lastExpr_ = code;
        } else {
            // Generate as a statement
            emitIndented("if (" + cond + ") {");
            indentLevel_++;
            if (auto* block = dynamic_cast<BlockExpr*>(node.thenBranch.get())) {
                for (auto& stmt : block->statements) {
                    stmt->accept(*this);
                }
                if (block->finalExpr) {
                    std::string val = generateExpr(*block->finalExpr);
                    emitIndented(val + ";");
                }
            } else {
                std::string val = generateExpr(*node.thenBranch);
                emitIndented(val + ";");
            }
            indentLevel_--;
            if (node.elseBranch) {
                emitIndented("} else {");
                indentLevel_++;
                if (auto* block = dynamic_cast<BlockExpr*>(node.elseBranch.get())) {
                    for (auto& stmt : block->statements) {
                        stmt->accept(*this);
                    }
                    if (block->finalExpr) {
                        std::string val = generateExpr(*block->finalExpr);
                        emitIndented(val + ";");
                    }
                } else {
                    std::string val = generateExpr(*node.elseBranch);
                    emitIndented(val + ";");
                }
                indentLevel_--;
            }
            emitIndented("}");
            lastExpr_ = "((void)0)";
        }
    }
}

void CCodeGenerator::visit(MatchExpr& node) {
    std::string subject = generateExpr(*node.subject);
    std::string tmp = freshTemp();
    std::string subjectTmp = freshTemp();

    if (inExpression_) {
        // Generate as a GCC statement expression
        std::string code = "({int64_t " + tmp + " = 0; ";
        code += "int64_t " + subjectTmp + " = (int64_t)(" + subject + "); ";

        for (size_t i = 0; i < node.arms.size(); ++i) {
            auto& arm = node.arms[i];
            std::string cond = generateMatchCondition(arm, subjectTmp);
            if (i == 0) {
                code += "if (" + cond + ") { ";
            } else {
                code += " else if (" + cond + ") { ";
            }
            code += tmp + " = (int64_t)(" + generateExpr(*arm.body) + "); }";
        }
        code += " " + tmp + ";})";
        lastExpr_ = code;
    } else {
        // Statement-level match
        emitIndented("{");
        indentLevel_++;
        emitIndented("int64_t " + subjectTmp + " = (int64_t)(" + subject + ");");

        for (size_t i = 0; i < node.arms.size(); ++i) {
            auto& arm = node.arms[i];
            std::string cond = generateMatchCondition(arm, subjectTmp);
            if (i == 0) {
                emitIndented("if (" + cond + ") {");
            } else {
                emitIndented("} else if (" + cond + ") {");
            }
            indentLevel_++;
            if (auto* block = dynamic_cast<BlockExpr*>(arm.body.get())) {
                for (auto& stmt : block->statements) {
                    stmt->accept(*this);
                }
                if (block->finalExpr) {
                    std::string val = generateExpr(*block->finalExpr);
                    emitIndented(val + ";");
                }
            } else {
                std::string val = generateExpr(*arm.body);
                emitIndented(val + ";");
            }
            indentLevel_--;
        }
        emitIndented("}");
        indentLevel_--;
        emitIndented("}");
        lastExpr_ = "((void)0)";
    }
}

void CCodeGenerator::visit(BlockExpr& node) {
    if (inExpression_) {
        // Generate as a GCC statement expression
        std::string code = "({";
        // We need to generate statements into a temporary buffer
        std::stringstream blockBuf;
        std::stringstream* prevStream = activeStream_;
        activeStream_ = &blockBuf;
        int prevIndent = indentLevel_;
        indentLevel_ = 0;

        for (auto& stmt : node.statements) {
            stmt->accept(*this);
        }

        activeStream_ = prevStream;
        indentLevel_ = prevIndent;

        code += blockBuf.str();
        if (node.finalExpr) {
            code += generateExpr(*node.finalExpr) + ";";
        } else {
            code += "((void)0);";
        }
        code += "})";
        lastExpr_ = code;
    } else {
        // Statement-level block
        emitIndented("{");
        indentLevel_++;
        for (auto& stmt : node.statements) {
            stmt->accept(*this);
        }
        if (node.finalExpr) {
            std::string val = generateExpr(*node.finalExpr);
            emitIndented(val + ";");
        }
        indentLevel_--;
        emitIndented("}");
        lastExpr_ = "((void)0)";
    }
}

void CCodeGenerator::visit(RangeExpr& node) {
    // Ranges are typically used in for loops; as a standalone expression,
    // generate a struct-like representation
    std::string start = generateExpr(*node.start);
    std::string end = generateExpr(*node.end);
    // For standalone use, just store as a comment
    lastExpr_ = "/* range " + start + ".." + (node.inclusive ? "=" : "") + end + " */0";
}

void CCodeGenerator::visit(SpreadExpr& node) {
    // Spread is handled in context (array literals, function calls)
    lastExpr_ = generateExpr(*node.expr) + " /* spread */";
}

void CCodeGenerator::visit(TryExpr& node) {
    // C doesn't have exceptions. Generate the try body and ignore catches.
    // A real implementation would use setjmp/longjmp.
    lastExpr_ = generateExpr(*node.tryBody) + " /* try/catch not fully supported */";
}

void CCodeGenerator::visit(CastExpr& node) {
    std::string expr = generateExpr(*node.expr);
    std::string targetType = mapType(node.targetType.get());
    lastExpr_ = "((" + targetType + ")(" + expr + "))";
}

// ═══════════════════════════════════════════════════════════════════════════
// Statement visitors
// ═══════════════════════════════════════════════════════════════════════════

void CCodeGenerator::visit(ExpressionStmt& node) {
    if (!node.expression) return;

    // Check if this is an if expression used as a statement
    if (auto* ifExpr = dynamic_cast<IfExpr*>(node.expression.get())) {
        bool prevInExpr = inExpression_;
        inExpression_ = false;
        ifExpr->accept(*this);
        inExpression_ = prevInExpr;
        return;
    }

    // Check if this is a match expression used as a statement
    if (auto* matchExpr = dynamic_cast<MatchExpr*>(node.expression.get())) {
        bool prevInExpr = inExpression_;
        inExpression_ = false;
        matchExpr->accept(*this);
        inExpression_ = prevInExpr;
        return;
    }

    // Check if this is a block expression used as a statement
    if (auto* blockExpr = dynamic_cast<BlockExpr*>(node.expression.get())) {
        bool prevInExpr = inExpression_;
        inExpression_ = false;
        blockExpr->accept(*this);
        inExpression_ = prevInExpr;
        return;
    }

    std::string expr = generateExpr(*node.expression);
    emitIndented(expr + ";");
}

void CCodeGenerator::visit(LetStmt& node) {
    std::string varName = patternToName(node.pattern.get());
    std::string cType;

    if (node.type) {
        cType = mapType(node.type.get());
    } else if (node.initializer) {
        // Try to infer type from the initializer
        // This is a heuristic — without full type inference we guess
        cType = inferTypeFromExpr(node.initializer.get());
    } else {
        cType = "int64_t";  // Default
    }

    if (node.initializer) {
        std::string init = generateExpr(*node.initializer);
        emitIndented(cType + " " + varName + " = " + init + ";");
    } else {
        // Uninitialized variable
        if (cType == "NyxString*") {
            emitIndented(cType + " " + varName + " = NULL;");
        } else if (cType.back() == '*') {
            emitIndented(cType + " " + varName + " = NULL;");
        } else {
            emitIndented(cType + " " + varName + " = 0;");
        }
    }

    // Handle tuple destructuring
    if (auto* tuplePat = dynamic_cast<TuplePattern*>(node.pattern.get())) {
        // The variable was assigned the whole tuple; now extract fields
        for (size_t i = 0; i < tuplePat->elements.size(); ++i) {
            std::string elemName = patternToName(tuplePat->elements[i].get());
            emitIndented("int64_t " + elemName + " = " + varName + "._" +
                         std::to_string(i) + ";");
        }
    }
}

void CCodeGenerator::visit(ReturnStmt& node) {
    if (node.value) {
        std::string val = generateExpr(*node.value);
        emitIndented("return " + val + ";");
    } else {
        emitIndented("return;");
    }
}

void CCodeGenerator::visit(BreakStmt& node) {
    (void)node;
    emitIndented("break;");
}

void CCodeGenerator::visit(ContinueStmt& node) {
    (void)node;
    emitIndented("continue;");
}

void CCodeGenerator::visit(WhileStmt& node) {
    std::string cond = generateExpr(*node.condition);
    emitIndented("while (" + cond + ") {");
    indentLevel_++;
    if (node.body) {
        node.body->accept(*this);
    }
    indentLevel_--;
    emitIndented("}");
}

void CCodeGenerator::visit(ForStmt& node) {
    std::string varName = patternToName(node.pattern.get());

    // Check if iterable is a range expression
    if (auto* range = dynamic_cast<RangeExpr*>(node.iterable.get())) {
        std::string start = generateExpr(*range->start);
        std::string end = generateExpr(*range->end);
        std::string cmp = range->inclusive ? "<=" : "<";

        emitIndented("for (int64_t " + varName + " = " + start +
                     "; " + varName + " " + cmp + " " + end +
                     "; " + varName + "++) {");
        indentLevel_++;
        if (node.body) {
            node.body->accept(*this);
        }
        indentLevel_--;
        emitIndented("}");
        return;
    }

    // General iterable (array)
    std::string iter = generateExpr(*node.iterable);
    std::string iterTmp = freshTemp();
    std::string idxTmp = freshTemp();

    emitIndented("{");
    indentLevel_++;
    emitIndented("NyxArray* " + iterTmp + " = " + iter + ";");
    emitIndented("for (int64_t " + idxTmp + " = 0; " + idxTmp + " < " +
                 iterTmp + "->length; " + idxTmp + "++) {");
    indentLevel_++;
    emitIndented("int64_t " + varName + " = (int64_t)(intptr_t)" +
                 iterTmp + "->data[" + idxTmp + "];");
    if (node.body) {
        node.body->accept(*this);
    }
    indentLevel_--;
    emitIndented("}");
    indentLevel_--;
    emitIndented("}");
}

void CCodeGenerator::visit(LoopStmt& node) {
    emitIndented("while (1) {");
    indentLevel_++;
    if (node.body) {
        node.body->accept(*this);
    }
    indentLevel_--;
    emitIndented("}");
}

void CCodeGenerator::visit(ParForStmt& node) {
    // Parallel for - for now, generate as sequential loop
    // TODO: Implement actual parallel execution with OpenMP or threads
    std::string varName = patternToName(node.pattern.get());
    
    // Check if iterable is a range expression
    if (auto* range = dynamic_cast<RangeExpr*>(node.iterable.get())) {
        std::string start = generateExpr(*range->start);
        std::string end = generateExpr(*range->end);
        std::string cmp = range->inclusive ? "<=" : "<";
        
        emitIndented("for (int64_t " + varName + " = " + start +
                     "; " + varName + " " + cmp + " " + end +
                     "; " + varName + "++) {");
        indentLevel_++;
        if (node.body) {
            node.body->accept(*this);
        }
        indentLevel_--;
        emitIndented("}");
        return;
    }
    
    // General iterable - same as ForStmt
    std::string iter = generateExpr(*node.iterable);
    std::string iterTmp = freshTemp();
    std::string idxTmp = freshTemp();
    
    emitIndented("{");
    indentLevel_++;
    emitIndented("NyxArray* " + iterTmp + " = " + iter + ";");
    emitIndented("for (int64_t " + idxTmp + " = 0; " + idxTmp + " < " +
                 iterTmp + "->length; " + idxTmp + "++) {");
    indentLevel_++;
    emitIndented("int64_t " + varName + " = (int64_t)(intptr_t)" +
                 iterTmp + "->data[" + idxTmp + "];");
    if (node.body) {
        node.body->accept(*this);
    }
    indentLevel_--;
    emitIndented("}");
    indentLevel_--;
    emitIndented("}");
}

void CCodeGenerator::visit(ThrowStmt& node) {
    if (node.value) {
        std::string val = generateExpr(*node.value);
        emitIndented("fprintf(stderr, \"Unhandled exception\\n\");");
        emitIndented("exit(1); /* throw " + val + " */");
    } else {
        emitIndented("fprintf(stderr, \"Unhandled exception\\n\");");
        emitIndented("exit(1);");
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// Declaration visitors
// ═══════════════════════════════════════════════════════════════════════════

void CCodeGenerator::visit(FunctionDecl& node) {
    std::string name = sanitizeName(node.name);
    if (!currentModulePrefix_.empty()) {
        name = currentModulePrefix_ + "_" + name;
    }

    std::string retType = mapType(node.returnType.get());
    declaredFunctions_.insert(name);

    // Function signature
    emit(retType + " " + name + "(");
    for (size_t i = 0; i < node.params.size(); ++i) {
        if (i > 0) emit(", ");
        std::string pType = mapType(node.params[i].type.get());
        std::string pName = sanitizeName(node.params[i].name);
        emit(pType + " " + pName);
    }
    if (node.params.empty()) emit("void");
    emitLine(") {");

    indentLevel_++;

    // Generate body
    if (node.body) {
        if (auto* block = dynamic_cast<BlockExpr*>(node.body.get())) {
            for (auto& stmt : block->statements) {
                stmt->accept(*this);
            }
            // If there's a final expression, it's the return value
            if (block->finalExpr) {
                std::string val = generateExpr(*block->finalExpr);
                if (retType != "void") {
                    emitIndented("return " + val + ";");
                } else {
                    emitIndented(val + ";");
                }
            }
        } else {
            // Body is a single expression — return it
            std::string val = generateExpr(*node.body);
            if (retType != "void") {
                emitIndented("return " + val + ";");
            } else {
                emitIndented(val + ";");
            }
        }
    }

    indentLevel_--;
    emitLine("}");
    emitLine("");
}

void CCodeGenerator::visit(StructDecl& node) {
    std::string name = sanitizeName(node.name);
    declaredStructs_.insert(name);

    // Struct definition
    emitLine("typedef struct " + name + " {");
    indentLevel_++;
    for (auto& field : node.fields) {
        std::string fType = mapType(field.type.get());
        std::string fName = sanitizeName(field.name);
        emitIndented(fType + " " + fName + ";");
    }
    indentLevel_--;
    emitLine("} " + name + ";");
    emitLine("");

    // Constructor function
    emit(name + " " + name + "_new(");
    for (size_t i = 0; i < node.fields.size(); ++i) {
        if (i > 0) emit(", ");
        std::string fType = mapType(node.fields[i].type.get());
        std::string fName = sanitizeName(node.fields[i].name);
        emit(fType + " " + fName);
    }
    if (node.fields.empty()) emit("void");
    emitLine(") {");
    indentLevel_++;
    emitIndented(name + " __result;");
    for (auto& field : node.fields) {
        std::string fName = sanitizeName(field.name);
        emitIndented("__result." + fName + " = " + fName + ";");
    }
    emitIndented("return __result;");
    indentLevel_--;
    emitLine("}");
    emitLine("");
}

void CCodeGenerator::visit(EnumDecl& node) {
    std::string name = sanitizeName(node.name);
    declaredEnums_.insert(name);

    // Tag enum
    emitLine("typedef enum {");
    indentLevel_++;
    for (size_t i = 0; i < node.variants.size(); ++i) {
        std::string vName = name + "_" + sanitizeName(node.variants[i].name);
        emitIndented(vName + (i + 1 < node.variants.size() ? "," : ""));
    }
    indentLevel_--;
    emitLine("} " + name + "_Tag;");
    emitLine("");

    // Tagged union struct
    emitLine("typedef struct {");
    indentLevel_++;
    emitIndented(name + "_Tag tag;");

    // Check if any variant has data
    bool hasData = false;
    for (auto& v : node.variants) {
        if (!v.tupleFields.empty() || !v.structFields.empty()) {
            hasData = true;
            break;
        }
    }

    if (hasData) {
        emitIndented("union {");
        indentLevel_++;
        for (auto& v : node.variants) {
            std::string vName = sanitizeName(v.name);
            if (!v.tupleFields.empty()) {
                emitIndented("struct {");
                indentLevel_++;
                for (size_t i = 0; i < v.tupleFields.size(); ++i) {
                    std::string fType = mapType(v.tupleFields[i].get());
                    emitIndented(fType + " _" + std::to_string(i) + ";");
                }
                indentLevel_--;
                emitIndented("} " + vName + ";");
            } else if (!v.structFields.empty()) {
                emitIndented("struct {");
                indentLevel_++;
                for (auto& sf : v.structFields) {
                    std::string fType = mapType(sf.type.get());
                    emitIndented(fType + " " + sanitizeName(sf.name) + ";");
                }
                indentLevel_--;
                emitIndented("} " + vName + ";");
            }
        }
        indentLevel_--;
        emitIndented("} data;");
    }

    indentLevel_--;
    emitLine("} " + name + ";");
    emitLine("");

    // Constructor functions for each variant
    for (auto& v : node.variants) {
        std::string vName = sanitizeName(v.name);
        std::string tagName = name + "_" + vName;

        if (v.tupleFields.empty() && v.structFields.empty()) {
            // Unit variant
            emitLine(name + " " + tagName + "_new(void) {");
            indentLevel_++;
            emitIndented(name + " __result;");
            emitIndented("__result.tag = " + tagName + ";");
            emitIndented("return __result;");
            indentLevel_--;
            emitLine("}");
        } else if (!v.tupleFields.empty()) {
            // Tuple variant
            emit(name + " " + tagName + "_new(");
            for (size_t i = 0; i < v.tupleFields.size(); ++i) {
                if (i > 0) emit(", ");
                std::string fType = mapType(v.tupleFields[i].get());
                emit(fType + " _" + std::to_string(i));
            }
            emitLine(") {");
            indentLevel_++;
            emitIndented(name + " __result;");
            emitIndented("__result.tag = " + tagName + ";");
            for (size_t i = 0; i < v.tupleFields.size(); ++i) {
                emitIndented("__result.data." + vName + "._" +
                             std::to_string(i) + " = _" + std::to_string(i) + ";");
            }
            emitIndented("return __result;");
            indentLevel_--;
            emitLine("}");
        } else {
            // Struct variant
            emit(name + " " + tagName + "_new(");
            for (size_t i = 0; i < v.structFields.size(); ++i) {
                if (i > 0) emit(", ");
                std::string fType = mapType(v.structFields[i].type.get());
                std::string fName = sanitizeName(v.structFields[i].name);
                emit(fType + " " + fName);
            }
            emitLine(") {");
            indentLevel_++;
            emitIndented(name + " __result;");
            emitIndented("__result.tag = " + tagName + ";");
            for (auto& sf : v.structFields) {
                std::string fName = sanitizeName(sf.name);
                emitIndented("__result.data." + vName + "." + fName + " = " + fName + ";");
            }
            emitIndented("return __result;");
            indentLevel_--;
            emitLine("}");
        }
        emitLine("");
    }
}

void CCodeGenerator::visit(TraitDecl& node) {
    // Traits don't have a direct C equivalent.
    // Generate a comment documenting the trait.
    emitLine("/* trait " + sanitizeName(node.name) + " — no C equivalent */");
}

void CCodeGenerator::visit(ImplDecl& node) {
    std::string targetName;
    if (auto* st = dynamic_cast<SimpleType*>(node.targetType.get())) {
        targetName = sanitizeName(st->name);
    } else {
        targetName = "UnknownType";
    }

    std::string prevImplTarget = currentImplTarget_;
    currentImplTarget_ = targetName;

    for (auto& method : node.methods) {
        std::string retType = mapType(method->returnType.get());
        std::string methodName = targetName + "_" + sanitizeName(method->name);

        emit(retType + " " + methodName + "(");
        bool first = true;
        for (size_t i = 0; i < method->params.size(); ++i) {
            if (!first) emit(", ");
            first = false;
            std::string pName = method->params[i].name;
            if (pName == "self") {
                emit(targetName + " " + sanitizeName(pName));
            } else {
                std::string pType = mapType(method->params[i].type.get());
                emit(pType + " " + sanitizeName(pName));
            }
        }
        if (method->params.empty()) emit("void");
        emitLine(") {");

        indentLevel_++;
        if (method->body) {
            if (auto* block = dynamic_cast<BlockExpr*>(method->body.get())) {
                for (auto& stmt : block->statements) {
                    stmt->accept(*this);
                }
                if (block->finalExpr) {
                    std::string val = generateExpr(*block->finalExpr);
                    if (retType != "void") {
                        emitIndented("return " + val + ";");
                    } else {
                        emitIndented(val + ";");
                    }
                }
            } else {
                std::string val = generateExpr(*method->body);
                if (retType != "void") {
                    emitIndented("return " + val + ";");
                } else {
                    emitIndented(val + ";");
                }
            }
        }
        indentLevel_--;
        emitLine("}");
        emitLine("");
    }

    currentImplTarget_ = prevImplTarget;
}

void CCodeGenerator::visit(TypeAliasDecl& node) {
    std::string name = sanitizeName(node.name);
    std::string target = mapType(node.type.get());
    typeAliases_[node.name] = target;
    emitLine("typedef " + target + " " + name + ";");
    emitLine("");
}

void CCodeGenerator::visit(ModuleDecl& node) {
    std::string prevPrefix = currentModulePrefix_;
    if (currentModulePrefix_.empty()) {
        currentModulePrefix_ = sanitizeName(node.name);
    } else {
        currentModulePrefix_ = currentModulePrefix_ + "_" + sanitizeName(node.name);
    }

    emitLine("/* module " + currentModulePrefix_ + " */");

    for (auto& stmt : node.body) {
        stmt->accept(*this);
    }

    currentModulePrefix_ = prevPrefix;
}

void CCodeGenerator::visit(UseDecl& node) {
    // Use declarations don't generate C code directly
    std::string path;
    for (size_t i = 0; i < node.path.size(); ++i) {
        if (i > 0) path += "::";
        path += node.path[i];
    }
    emitLine("/* use " + path + " */");
}

void CCodeGenerator::visit(ConstDecl& node) {
    std::string name = sanitizeName(node.name);
    std::string cType = mapType(node.type.get());

    if (node.value) {
        std::string val = generateExpr(*node.value);
        // For string constants, use a global variable (not const pointer to heap)
        if (cType == "NyxString*") {
            emitLine("/* const " + name + " initialized at runtime */");
            emitLine("NyxString* " + name + ";");
        } else {
            emitLine("const " + cType + " " + name + " = " + val + ";");
        }
    } else {
        emitLine("const " + cType + " " + name + " = 0;");
    }
    emitLine("");
}

// ═══════════════════════════════════════════════════════════════════════════
// Pattern visitors
// ═══════════════════════════════════════════════════════════════════════════

void CCodeGenerator::visit(LiteralPattern& node) {
    if (node.literal) {
        lastExpr_ = generateExpr(*node.literal);
    } else {
        lastExpr_ = "0";
    }
}

void CCodeGenerator::visit(IdentifierPattern& node) {
    lastExpr_ = sanitizeName(node.name);
}

void CCodeGenerator::visit(WildcardPattern& node) {
    (void)node;
    lastExpr_ = "1 /* wildcard */";
}

void CCodeGenerator::visit(TuplePattern& node) {
    (void)node;
    lastExpr_ = "1 /* tuple pattern */";
}

void CCodeGenerator::visit(StructPattern& node) {
    (void)node;
    lastExpr_ = "1 /* struct pattern */";
}

void CCodeGenerator::visit(EnumPattern& node) {
    lastExpr_ = sanitizeName(node.enumName) + "_" + sanitizeName(node.variantName);
}

void CCodeGenerator::visit(OrPattern& node) {
    (void)node;
    lastExpr_ = "1 /* or pattern */";
}

void CCodeGenerator::visit(RangePattern& node) {
    (void)node;
    lastExpr_ = "1 /* range pattern */";
}

// ═══════════════════════════════════════════════════════════════════════════
// Type annotation visitors
// ═══════════════════════════════════════════════════════════════════════════

void CCodeGenerator::visit(SimpleType& node) {
    lastExpr_ = mapSimpleType(node.name);
}

void CCodeGenerator::visit(ArrayType& node) {
    (void)node;
    lastExpr_ = "NyxArray*";
}

void CCodeGenerator::visit(TupleType& node) {
    (void)node;
    lastExpr_ = "void*";
}

void CCodeGenerator::visit(FunctionType& node) {
    std::string ret = mapType(node.returnType.get());
    std::string params;
    for (size_t i = 0; i < node.paramTypes.size(); ++i) {
        if (i > 0) params += ", ";
        params += mapType(node.paramTypes[i].get());
    }
    if (node.paramTypes.empty()) params = "void";
    lastExpr_ = ret + " (*)(" + params + ")";
}

void CCodeGenerator::visit(OptionalType& node) {
    std::string inner = mapType(node.innerType.get());
    if (inner.back() == '*') {
        lastExpr_ = inner;
    } else {
        lastExpr_ = inner;
    }
}

void CCodeGenerator::visit(GenericType& node) {
    lastExpr_ = mapSimpleType(node.name);
}

// ═══════════════════════════════════════════════════════════════════════════
// Internal helpers (match condition generation, type inference)
// ═══════════════════════════════════════════════════════════════════════════

std::string CCodeGenerator::generateMatchCondition(MatchArm& arm, const std::string& subject) {
    std::string cond;

    if (auto* litPat = dynamic_cast<LiteralPattern*>(arm.pattern.get())) {
        std::string val = generateExpr(*litPat->literal);
        cond = "(" + subject + " == " + val + ")";
    } else if (dynamic_cast<IdentifierPattern*>(arm.pattern.get())) {
        // Binding pattern — always matches, but binds the value
        // We'd need to emit a variable declaration in the arm body
        cond = "1";
    } else if (dynamic_cast<WildcardPattern*>(arm.pattern.get())) {
        cond = "1";  // Always matches
    } else if (auto* enumPat = dynamic_cast<EnumPattern*>(arm.pattern.get())) {
        std::string tag = sanitizeName(enumPat->enumName) + "_" +
                          sanitizeName(enumPat->variantName);
        cond = "(" + subject + ".tag == " + tag + ")";
    } else if (auto* orPat = dynamic_cast<OrPattern*>(arm.pattern.get())) {
        // Generate OR of all alternatives
        cond = "(";
        for (size_t i = 0; i < orPat->alternatives.size(); ++i) {
            if (i > 0) cond += " || ";
            if (auto* lit = dynamic_cast<LiteralPattern*>(orPat->alternatives[i].get())) {
                std::string val = generateExpr(*lit->literal);
                cond += "(" + subject + " == " + val + ")";
            } else {
                cond += "1";
            }
        }
        cond += ")";
    } else if (auto* rangePat = dynamic_cast<RangePattern*>(arm.pattern.get())) {
        std::string start = generateExpr(*rangePat->start);
        std::string end = generateExpr(*rangePat->end);
        std::string cmp = rangePat->inclusive ? "<=" : "<";
        cond = "(" + subject + " >= " + start + " && " + subject + " " + cmp + " " + end + ")";
    } else {
        cond = "1";  // Default: always match
    }

    // Add guard if present
    if (arm.guard) {
        std::string guardExpr = generateExpr(*arm.guard);
        cond = "(" + cond + " && (" + guardExpr + "))";
    }

    return cond;
}

std::string CCodeGenerator::inferTypeFromExpr(Expr* expr) {
    if (!expr) return "int64_t";

    if (dynamic_cast<NumberLiteral*>(expr)) return "int64_t";
    if (dynamic_cast<FloatLiteral*>(expr)) return "double";
    if (dynamic_cast<BoolLiteral*>(expr)) return "bool";
    if (dynamic_cast<StringLiteral*>(expr)) return "NyxString*";
    if (dynamic_cast<CharLiteral*>(expr)) return "char";
    if (dynamic_cast<NilLiteral*>(expr)) return "void*";
    if (dynamic_cast<ArrayLiteral*>(expr)) return "NyxArray*";

    if (auto* call = dynamic_cast<CallExpr*>(expr)) {
        if (auto* id = dynamic_cast<IdentifierExpr*>(call->callee.get())) {
            if (id->name == "nyx_string_new" || id->name == "readLine" ||
                id->name == "read_line" || id->name == "toString" ||
                id->name == "nyx_readLine") {
                return "NyxString*";
            }
            // If calling a known struct constructor
            if (declaredStructs_.count(id->name)) {
                return id->name;
            }
        }
    }

    if (auto* cast = dynamic_cast<CastExpr*>(expr)) {
        return mapType(cast->targetType.get());
    }

    if (auto* structLit = dynamic_cast<StructLiteral*>(expr)) {
        return sanitizeName(structLit->name);
    }

    if (auto* ifExpr = dynamic_cast<IfExpr*>(expr)) {
        if (ifExpr->thenBranch) {
            return inferTypeFromExpr(ifExpr->thenBranch.get());
        }
    }

    if (auto* block = dynamic_cast<BlockExpr*>(expr)) {
        if (block->finalExpr) {
            return inferTypeFromExpr(block->finalExpr.get());
        }
    }

    return "int64_t";  // Default
}

} // namespace nyx
