#include "interpreter.h"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <cassert>

namespace nyx {

// ═══════════════════════════════════════════════════════════════════════════
// Construction & top-level execution
// ═══════════════════════════════════════════════════════════════════════════

Interpreter::Interpreter()
    : environment(std::make_shared<Environment>()),
      lastResult_(Value::makeNil()) {
    registerBuiltins();
}

void Interpreter::execute(Program& program) {
    for (auto& stmt : program.statements) {
        stmt->accept(*this);
    }
}

ValuePtr Interpreter::evaluate(Expr& expr) {
    expr.accept(*this);
    return lastResult_;
}

void Interpreter::executeBlock(std::vector<StmtPtr>& stmts,
                                std::shared_ptr<Environment> env) {
    auto previous = environment;
    environment = env;
    try {
        for (auto& stmt : stmts) {
            stmt->accept(*this);
        }
    } catch (...) {
        environment = previous;
        throw;
    }
    environment = previous;
}

[[noreturn]] void Interpreter::runtimeError(const std::string& msg,
                                             const SourceLocation& loc) {
    std::string full = "[Runtime Error] " + loc.toString() + ": " + msg;
    throw std::runtime_error(full);
}

// ═══════════════════════════════════════════════════════════════════════════
// Built-in functions
// ═══════════════════════════════════════════════════════════════════════════

void Interpreter::registerBuiltins() {
    // println(value) — prints value followed by newline
    environment->define("println", Value::makeBuiltin("println", -1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            for (size_t i = 0; i < args.size(); ++i) {
                if (i > 0) std::cout << " ";
                std::cout << args[i]->toString();
            }
            std::cout << std::endl;
            return Value::makeVoid();
        }), false);

    // print(value) — prints value without newline
    environment->define("print", Value::makeBuiltin("print", -1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            for (size_t i = 0; i < args.size(); ++i) {
                if (i > 0) std::cout << " ";
                std::cout << args[i]->toString();
            }
            std::cout << std::flush;
            return Value::makeVoid();
        }), false);

    // readLine() — reads a line from stdin, returns string
    environment->define("readLine", Value::makeBuiltin("readLine", 0,
        [](Interpreter&, std::vector<ValuePtr>) -> ValuePtr {
            std::string line;
            std::getline(std::cin, line);
            return Value::makeString(line);
        }), false);

    // toString(value) — converts any value to string
    environment->define("toString", Value::makeBuiltin("toString", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            return Value::makeString(args[0]->toString());
        }), false);

    // len(collection) — returns length of array/string/map
    environment->define("len", Value::makeBuiltin("len", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            auto& val = args[0];
            switch (val->kind) {
                case Value::Kind::String:
                    return Value::makeInt(static_cast<int64_t>(val->stringVal.size()));
                case Value::Kind::Array:
                    return Value::makeInt(static_cast<int64_t>(
                        val->arrayVal ? val->arrayVal->elements.size() : 0));
                case Value::Kind::Map:
                    return Value::makeInt(static_cast<int64_t>(
                        val->mapVal ? val->mapVal->entries.size() : 0));
                case Value::Kind::Tuple:
                    return Value::makeInt(static_cast<int64_t>(
                        val->tupleVal ? val->tupleVal->elements.size() : 0));
                default:
                    throw std::runtime_error("len() requires a string, array, map, or tuple");
            }
        }), false);

    // typeof(value) — returns type name as string
    environment->define("typeof", Value::makeBuiltin("typeof", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            return Value::makeString(args[0]->typeName());
        }), false);

    // push(array, value) — appends to array (mutates)
    environment->define("push", Value::makeBuiltin("push", 2,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            if (!args[0]->isArray()) {
                throw std::runtime_error("push() requires an array as first argument");
            }
            args[0]->arrayVal->elements.push_back(args[1]);
            return Value::makeVoid();
        }), false);

    // pop(array) — removes and returns last element
    environment->define("pop", Value::makeBuiltin("pop", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            if (!args[0]->isArray()) {
                throw std::runtime_error("pop() requires an array");
            }
            auto& elems = args[0]->arrayVal->elements;
            if (elems.empty()) {
                throw std::runtime_error("pop() on empty array");
            }
            auto val = elems.back();
            elems.pop_back();
            return val;
        }), false);

    // keys(map) — returns array of map keys
    environment->define("keys", Value::makeBuiltin("keys", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            if (!args[0]->isMap()) {
                throw std::runtime_error("keys() requires a map");
            }
            std::vector<ValuePtr> result;
            for (auto& [k, v] : args[0]->mapVal->entries) {
                result.push_back(k);
            }
            return Value::makeArray(std::move(result));
        }), false);

    // values(map) — returns array of map values
    environment->define("values", Value::makeBuiltin("values", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            if (!args[0]->isMap()) {
                throw std::runtime_error("values() requires a map");
            }
            std::vector<ValuePtr> result;
            for (auto& [k, v] : args[0]->mapVal->entries) {
                result.push_back(v);
            }
            return Value::makeArray(std::move(result));
        }), false);

    // parseInt(string) — parse string to int
    environment->define("parseInt", Value::makeBuiltin("parseInt", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            if (!args[0]->isString()) {
                throw std::runtime_error("parseInt() requires a string");
            }
            try {
                return Value::makeInt(std::stoll(args[0]->stringVal));
            } catch (...) {
                return Value::makeNil();
            }
        }), false);

    // parseFloat(string) — parse string to float
    environment->define("parseFloat", Value::makeBuiltin("parseFloat", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            if (!args[0]->isString()) {
                throw std::runtime_error("parseFloat() requires a string");
            }
            try {
                return Value::makeFloat(std::stod(args[0]->stringVal));
            } catch (...) {
                return Value::makeNil();
            }
        }), false);

    // abs(number) — absolute value
    environment->define("abs", Value::makeBuiltin("abs", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            if (args[0]->isInt()) {
                return Value::makeInt(std::abs(args[0]->intVal));
            }
            if (args[0]->isFloat()) {
                return Value::makeFloat(std::fabs(args[0]->floatVal));
            }
            throw std::runtime_error("abs() requires a number");
        }), false);

    // min(a, b) — minimum
    environment->define("min", Value::makeBuiltin("min", 2,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            return args[0]->compare(args[1]) <= 0 ? args[0] : args[1];
        }), false);

    // max(a, b) — maximum
    environment->define("max", Value::makeBuiltin("max", 2,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            return args[0]->compare(args[1]) >= 0 ? args[0] : args[1];
        }), false);

    // sqrt(number) — square root
    environment->define("sqrt", Value::makeBuiltin("sqrt", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            return Value::makeFloat(std::sqrt(args[0]->toFloat()));
        }), false);

    // floor(number) — floor
    environment->define("floor", Value::makeBuiltin("floor", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            return Value::makeInt(static_cast<int64_t>(std::floor(args[0]->toFloat())));
        }), false);

    // ceil(number) — ceiling
    environment->define("ceil", Value::makeBuiltin("ceil", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            return Value::makeInt(static_cast<int64_t>(std::ceil(args[0]->toFloat())));
        }), false);

    // range(start, end) — creates an array [start, start+1, ..., end-1]
    environment->define("range", Value::makeBuiltin("range", 2,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            if (!args[0]->isInt() || !args[1]->isInt()) {
                throw std::runtime_error("range() requires integer arguments");
            }
            int64_t start = args[0]->intVal;
            int64_t end = args[1]->intVal;
            std::vector<ValuePtr> elems;
            for (int64_t i = start; i < end; ++i) {
                elems.push_back(Value::makeInt(i));
            }
            return Value::makeArray(std::move(elems));
        }), false);

    // assert(condition, message) — assert with custom message
    environment->define("assert", Value::makeBuiltin("assert", 2,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            if (!args[0]->isBool() || args[0]->boolVal != true) {
                std::string msg = args.size() > 1 ? args[1]->toString() : "Assertion failed";
                throw std::runtime_error("[Assertion Failed] " + msg);
            }
            return Value::makeVoid();
        }), false);

    // panic(message) — throw a runtime error
    environment->define("panic", Value::makeBuiltin("panic", 1,
        [](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            std::string msg = args[0]->toString();
            throw std::runtime_error("[Panic] " + msg);
        }), false);
}

// ═══════════════════════════════════════════════════════════════════════════
// Function calling
// ═══════════════════════════════════════════════════════════════════════════

ValuePtr Interpreter::callFunction(ValuePtr callee, std::vector<ValuePtr> args,
                                    const SourceLocation& loc) {
    if (!callee->isCallable()) {
        runtimeError("Value is not callable", loc);
    }

    auto& callable = *callee->callableVal;

    // Check arity (if not variadic)
    if (callable.arity >= 0 && static_cast<int>(args.size()) != callable.arity) {
        runtimeError("Expected " + std::to_string(callable.arity) +
                     " arguments but got " + std::to_string(args.size()), loc);
    }

    // Built-in function
    if (callable.isBuiltin()) {
        return callable.builtin(*this, std::move(args));
    }

    // User-defined function
    if (callable.declaration) {
        auto funcEnv = std::make_shared<Environment>(callable.closure);

        auto& params = callable.declaration->params;
        for (size_t i = 0; i < params.size(); ++i) {
            ValuePtr argVal;
            if (i < args.size()) {
                argVal = args[i];
            } else if (params[i].defaultValue) {
                argVal = evaluate(*params[i].defaultValue);
            } else {
                runtimeError("Missing argument for parameter '" + params[i].name + "'", loc);
            }
            funcEnv->define(params[i].name, argVal, params[i].isMutable);
        }

        try {
            if (callable.declaration->body) {
                evaluate(*callable.declaration->body);
            }
        } catch (ReturnSignal& ret) {
            return ret.value ? ret.value : Value::makeVoid();
        }

        return lastResult_;
    }

    // Lambda
    if (callable.lambda) {
        auto funcEnv = std::make_shared<Environment>(callable.closure);

        auto& params = callable.lambda->params;
        for (size_t i = 0; i < params.size(); ++i) {
            ValuePtr argVal = (i < args.size()) ? args[i] : Value::makeNil();
            funcEnv->define(params[i].name, argVal, false);
        }

        auto previous = environment;
        environment = funcEnv;
        ValuePtr result;
        try {
            result = evaluate(*callable.lambda->body);
        } catch (ReturnSignal& ret) {
            result = ret.value ? ret.value : Value::makeVoid();
        } catch (...) {
            environment = previous;
            throw;
        }
        environment = previous;
        return result;
    }

    runtimeError("Invalid callable", loc);
}

// ═══════════════════════════════════════════════════════════════════════════
// Pattern matching
// ═══════════════════════════════════════════════════════════════════════════

bool Interpreter::matchPattern(Pattern& pattern, ValuePtr value,
                                std::shared_ptr<Environment> env) {
    // Wildcard — always matches
    if (auto* p = dynamic_cast<WildcardPattern*>(&pattern)) {
        (void)p;
        return true;
    }

    // Identifier — always matches, binds the value
    if (auto* p = dynamic_cast<IdentifierPattern*>(&pattern)) {
        env->define(p->name, value, p->isMutable);
        return true;
    }

    // Literal — compare values
    if (auto* p = dynamic_cast<LiteralPattern*>(&pattern)) {
        auto litVal = evaluate(*p->literal);
        return value->equals(litVal);
    }

    // Tuple — destructure
    if (auto* p = dynamic_cast<TuplePattern*>(&pattern)) {
        if (value->kind != Value::Kind::Tuple || !value->tupleVal) return false;
        if (p->elements.size() != value->tupleVal->elements.size()) return false;
        for (size_t i = 0; i < p->elements.size(); ++i) {
            if (!matchPattern(*p->elements[i], value->tupleVal->elements[i], env)) {
                return false;
            }
        }
        return true;
    }

    // Struct — destructure
    if (auto* p = dynamic_cast<StructPattern*>(&pattern)) {
        if (value->kind != Value::Kind::Struct || !value->structVal) return false;
        if (value->structVal->typeName != p->structName) return false;
        for (auto& [fieldName, fieldPattern] : p->fields) {
            auto it = value->structVal->fields.find(fieldName);
            if (it == value->structVal->fields.end()) return false;
            if (!matchPattern(*fieldPattern, it->second, env)) return false;
        }
        return true;
    }

    // Enum variant
    if (auto* p = dynamic_cast<EnumPattern*>(&pattern)) {
        if (value->kind != Value::Kind::EnumVariant || !value->enumVal) return false;
        // Match variant name (allow empty enumName for unqualified patterns)
        if (!p->enumName.empty() && value->enumVal->enumName != p->enumName) return false;
        if (value->enumVal->variantName != p->variantName) return false;

        // Match tuple fields
        if (!p->fields.empty()) {
            if (p->fields.size() != value->enumVal->tupleValues.size()) return false;
            for (size_t i = 0; i < p->fields.size(); ++i) {
                if (!matchPattern(*p->fields[i], value->enumVal->tupleValues[i], env)) {
                    return false;
                }
            }
        }
        return true;
    }

    // Or pattern — try each alternative
    if (auto* p = dynamic_cast<OrPattern*>(&pattern)) {
        for (auto& alt : p->alternatives) {
            // Create a temporary env to test the match without polluting the real env
            auto tempEnv = std::make_shared<Environment>(env->parent());
            if (matchPattern(*alt, value, tempEnv)) {
                // Re-match with the real env to bind variables
                matchPattern(*alt, value, env);
                return true;
            }
        }
        return false;
    }

    // Range pattern
    if (auto* p = dynamic_cast<RangePattern*>(&pattern)) {
        auto startVal = evaluate(*p->start);
        auto endVal = evaluate(*p->end);
        int cmpStart = value->compare(startVal);
        int cmpEnd = value->compare(endVal);
        if (p->inclusive) {
            return cmpStart >= 0 && cmpEnd <= 0;
        } else {
            return cmpStart >= 0 && cmpEnd < 0;
        }
    }

    return false;
}

// ═══════════════════════════════════════════════════════════════════════════
// Expression visitors
// ═══════════════════════════════════════════════════════════════════════════

void Interpreter::visit(NumberLiteral& node) {
    lastResult_ = Value::makeInt(node.value);
}

void Interpreter::visit(FloatLiteral& node) {
    lastResult_ = Value::makeFloat(node.value);
}

void Interpreter::visit(BoolLiteral& node) {
    lastResult_ = Value::makeBool(node.value);
}

void Interpreter::visit(StringLiteral& node) {
    lastResult_ = Value::makeString(node.value);
}

void Interpreter::visit(CharLiteral& node) {
    lastResult_ = Value::makeChar(node.value);
}

void Interpreter::visit(NilLiteral& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(IdentifierExpr& node) {
    lastResult_ = environment->get(node.name);
}

// ── Binary expressions ──────────────────────────────────────────────────

void Interpreter::visit(BinaryExpr& node) {
    // Short-circuit logical operators
    if (node.op == TokenType::KwAnd) {
        auto left = evaluate(*node.left);
        if (!left->isTruthy()) {
            lastResult_ = left;
            return;
        }
        lastResult_ = evaluate(*node.right);
        return;
    }
    if (node.op == TokenType::KwOr) {
        auto left = evaluate(*node.left);
        if (left->isTruthy()) {
            lastResult_ = left;
            return;
        }
        lastResult_ = evaluate(*node.right);
        return;
    }

    // Null coalescing
    if (node.op == TokenType::DoubleQuestion) {
        auto left = evaluate(*node.left);
        if (!left->isNil()) {
            lastResult_ = left;
            return;
        }
        lastResult_ = evaluate(*node.right);
        return;
    }

    auto left = evaluate(*node.left);
    auto right = evaluate(*node.right);

    switch (node.op) {
        // ── Arithmetic ──────────────────────────────────────────────
        case TokenType::Plus: {
            if (left->isString() && right->isString()) {
                lastResult_ = Value::makeString(left->stringVal + right->stringVal);
            } else if (left->isString()) {
                lastResult_ = Value::makeString(left->stringVal + right->toString());
            } else if (right->isString()) {
                lastResult_ = Value::makeString(left->toString() + right->stringVal);
            } else if (left->isInt() && right->isInt()) {
                lastResult_ = Value::makeInt(left->intVal + right->intVal);
            } else if (left->isNumeric() && right->isNumeric()) {
                lastResult_ = Value::makeFloat(left->toFloat() + right->toFloat());
            } else {
                runtimeError("Operands must be numbers or strings for '+'", node.location);
            }
            return;
        }
        case TokenType::Minus: {
            if (left->isInt() && right->isInt()) {
                lastResult_ = Value::makeInt(left->intVal - right->intVal);
            } else if (left->isNumeric() && right->isNumeric()) {
                lastResult_ = Value::makeFloat(left->toFloat() - right->toFloat());
            } else {
                runtimeError("Operands must be numbers for '-'", node.location);
            }
            return;
        }
        case TokenType::Star: {
            if (left->isInt() && right->isInt()) {
                lastResult_ = Value::makeInt(left->intVal * right->intVal);
            } else if (left->isNumeric() && right->isNumeric()) {
                lastResult_ = Value::makeFloat(left->toFloat() * right->toFloat());
            } else {
                runtimeError("Operands must be numbers for '*'", node.location);
            }
            return;
        }
        case TokenType::Slash: {
            if (left->isInt() && right->isInt()) {
                if (right->intVal == 0) {
                    runtimeError("Division by zero", node.location);
                }
                lastResult_ = Value::makeInt(left->intVal / right->intVal);
            } else if (left->isNumeric() && right->isNumeric()) {
                double divisor = right->toFloat();
                if (divisor == 0.0) {
                    runtimeError("Division by zero", node.location);
                }
                lastResult_ = Value::makeFloat(left->toFloat() / divisor);
            } else {
                runtimeError("Operands must be numbers for '/'", node.location);
            }
            return;
        }
        case TokenType::Percent: {
            if (left->isInt() && right->isInt()) {
                if (right->intVal == 0) {
                    runtimeError("Modulo by zero", node.location);
                }
                lastResult_ = Value::makeInt(left->intVal % right->intVal);
            } else if (left->isNumeric() && right->isNumeric()) {
                lastResult_ = Value::makeFloat(std::fmod(left->toFloat(), right->toFloat()));
            } else {
                runtimeError("Operands must be numbers for '%'", node.location);
            }
            return;
        }

        // ── Comparison ──────────────────────────────────────────────
        case TokenType::EqualEqual:
            lastResult_ = Value::makeBool(left->equals(right));
            return;
        case TokenType::BangEqual:
            lastResult_ = Value::makeBool(!left->equals(right));
            return;
        case TokenType::Less:
            lastResult_ = Value::makeBool(left->compare(right) < 0);
            return;
        case TokenType::LessEqual:
            lastResult_ = Value::makeBool(left->compare(right) <= 0);
            return;
        case TokenType::Greater:
            lastResult_ = Value::makeBool(left->compare(right) > 0);
            return;
        case TokenType::GreaterEqual:
            lastResult_ = Value::makeBool(left->compare(right) >= 0);
            return;

        // ── Bitwise ─────────────────────────────────────────────────
        case TokenType::Ampersand: {
            if (left->isInt() && right->isInt()) {
                lastResult_ = Value::makeInt(left->intVal & right->intVal);
            } else {
                runtimeError("Bitwise '&' requires integer operands", node.location);
            }
            return;
        }
        case TokenType::Pipe: {
            if (left->isInt() && right->isInt()) {
                lastResult_ = Value::makeInt(left->intVal | right->intVal);
            } else {
                runtimeError("Bitwise '|' requires integer operands", node.location);
            }
            return;
        }
        case TokenType::Caret: {
            if (left->isInt() && right->isInt()) {
                lastResult_ = Value::makeInt(left->intVal ^ right->intVal);
            } else {
                runtimeError("Bitwise '^' requires integer operands", node.location);
            }
            return;
        }
        case TokenType::ShiftLeft: {
            if (left->isInt() && right->isInt()) {
                lastResult_ = Value::makeInt(left->intVal << right->intVal);
            } else {
                runtimeError("Bitwise '<<' requires integer operands", node.location);
            }
            return;
        }
        case TokenType::ShiftRight: {
            if (left->isInt() && right->isInt()) {
                lastResult_ = Value::makeInt(left->intVal >> right->intVal);
            } else {
                runtimeError("Bitwise '>>' requires integer operands", node.location);
            }
            return;
        }

        default:
            runtimeError("Unknown binary operator", node.location);
    }
}

// ── Unary expressions ───────────────────────────────────────────────────

void Interpreter::visit(UnaryExpr& node) {
    auto operand = evaluate(*node.operand);

    switch (node.op) {
        case TokenType::Minus: {
            if (operand->isInt()) {
                lastResult_ = Value::makeInt(-operand->intVal);
            } else if (operand->isFloat()) {
                lastResult_ = Value::makeFloat(-operand->floatVal);
            } else {
                runtimeError("Unary '-' requires a number", node.location);
            }
            return;
        }
        case TokenType::KwNot:
        case TokenType::Bang: {
            lastResult_ = Value::makeBool(!operand->isTruthy());
            return;
        }
        case TokenType::Tilde: {
            if (operand->isInt()) {
                lastResult_ = Value::makeInt(~operand->intVal);
            } else {
                runtimeError("Bitwise '~' requires an integer", node.location);
            }
            return;
        }
        default:
            runtimeError("Unknown unary operator", node.location);
    }
}

// ── Call expression ─────────────────────────────────────────────────────

void Interpreter::visit(CallExpr& node) {
    auto callee = evaluate(*node.callee);

    std::vector<ValuePtr> args;
    args.reserve(node.arguments.size());
    for (auto& arg : node.arguments) {
        args.push_back(evaluate(*arg));
    }

    lastResult_ = callFunction(callee, std::move(args), node.location);
}

// ── Index expression ────────────────────────────────────────────────────

void Interpreter::visit(IndexExpr& node) {
    auto object = evaluate(*node.object);
    auto index = evaluate(*node.index);

    if (object->isArray()) {
        if (!index->isInt()) {
            runtimeError("Array index must be an integer", node.location);
        }
        auto& elems = object->arrayVal->elements;
        int64_t idx = index->intVal;
        if (idx < 0) idx += static_cast<int64_t>(elems.size());
        if (idx < 0 || idx >= static_cast<int64_t>(elems.size())) {
            runtimeError("Array index " + std::to_string(index->intVal) +
                         " out of bounds (size " + std::to_string(elems.size()) + ")",
                         node.location);
        }
        lastResult_ = elems[static_cast<size_t>(idx)];
        return;
    }

    if (object->isString()) {
        if (!index->isInt()) {
            runtimeError("String index must be an integer", node.location);
        }
        int64_t idx = index->intVal;
        if (idx < 0) idx += static_cast<int64_t>(object->stringVal.size());
        if (idx < 0 || idx >= static_cast<int64_t>(object->stringVal.size())) {
            runtimeError("String index out of bounds", node.location);
        }
        lastResult_ = Value::makeChar(object->stringVal[static_cast<size_t>(idx)]);
        return;
    }

    if (object->isMap()) {
        for (auto& [k, v] : object->mapVal->entries) {
            if (k->equals(index)) {
                lastResult_ = v;
                return;
            }
        }
        lastResult_ = Value::makeNil();
        return;
    }

    if (object->isTuple()) {
        if (!index->isInt()) {
            runtimeError("Tuple index must be an integer", node.location);
        }
        int64_t idx = index->intVal;
        if (idx < 0 || idx >= static_cast<int64_t>(object->tupleVal->elements.size())) {
            runtimeError("Tuple index out of bounds", node.location);
        }
        lastResult_ = object->tupleVal->elements[static_cast<size_t>(idx)];
        return;
    }

    runtimeError("Cannot index into value of type '" + object->typeName() + "'",
                 node.location);
}

// ── Member access ───────────────────────────────────────────────────────

void Interpreter::visit(MemberAccessExpr& node) {
    auto object = evaluate(*node.object);

    if (object->isStruct()) {
        auto it = object->structVal->fields.find(node.member);
        if (it != object->structVal->fields.end()) {
            lastResult_ = it->second;
            return;
        }
        runtimeError("Struct '" + object->structVal->typeName +
                     "' has no field '" + node.member + "'", node.location);
    }

    if (object->isTuple()) {
        // Support .0, .1, etc.
        try {
            size_t idx = std::stoull(node.member);
            if (idx < object->tupleVal->elements.size()) {
                lastResult_ = object->tupleVal->elements[idx];
                return;
            }
            runtimeError("Tuple index " + node.member + " out of bounds", node.location);
        } catch (...) {
            runtimeError("Invalid tuple member '" + node.member + "'", node.location);
        }
    }

    if (object->isArray()) {
        if (node.member == "length" || node.member == "len") {
            lastResult_ = Value::makeInt(
                static_cast<int64_t>(object->arrayVal->elements.size()));
            return;
        }
    }

    if (object->isString()) {
        if (node.member == "length" || node.member == "len") {
            lastResult_ = Value::makeInt(
                static_cast<int64_t>(object->stringVal.size()));
            return;
        }
    }

    if (object->isMap()) {
        if (node.member == "length" || node.member == "len") {
            lastResult_ = Value::makeInt(
                static_cast<int64_t>(object->mapVal->entries.size()));
            return;
        }
    }

    if (object->isEnumVariant()) {
        // Access tuple values by index
        try {
            size_t idx = std::stoull(node.member);
            if (idx < object->enumVal->tupleValues.size()) {
                lastResult_ = object->enumVal->tupleValues[idx];
                return;
            }
        } catch (...) {}
        // Access struct values by name
        auto it = object->enumVal->structValues.find(node.member);
        if (it != object->enumVal->structValues.end()) {
            lastResult_ = it->second;
            return;
        }
    }

    runtimeError("Cannot access member '" + node.member + "' on value of type '" +
                 object->typeName() + "'", node.location);
}

// ── Method call ─────────────────────────────────────────────────────────

void Interpreter::visit(MethodCallExpr& node) {
    auto object = evaluate(*node.object);

    // Evaluate arguments
    std::vector<ValuePtr> args;
    args.reserve(node.arguments.size());
    for (auto& arg : node.arguments) {
        args.push_back(evaluate(*arg));
    }

    // ── Array methods ───────────────────────────────────────────────
    if (object->isArray()) {
        auto& elems = object->arrayVal->elements;

        if (node.method == "push") {
            if (args.empty()) runtimeError("push() requires an argument", node.location);
            elems.push_back(args[0]);
            lastResult_ = Value::makeVoid();
            return;
        }
        if (node.method == "pop") {
            if (elems.empty()) runtimeError("pop() on empty array", node.location);
            auto val = elems.back();
            elems.pop_back();
            lastResult_ = val;
            return;
        }
        if (node.method == "len" || node.method == "length") {
            lastResult_ = Value::makeInt(static_cast<int64_t>(elems.size()));
            return;
        }
        if (node.method == "contains") {
            if (args.empty()) runtimeError("contains() requires an argument", node.location);
            for (auto& e : elems) {
                if (e->equals(args[0])) {
                    lastResult_ = Value::makeBool(true);
                    return;
                }
            }
            lastResult_ = Value::makeBool(false);
            return;
        }
        if (node.method == "reverse") {
            std::reverse(elems.begin(), elems.end());
            lastResult_ = object;
            return;
        }
        if (node.method == "sort") {
            std::sort(elems.begin(), elems.end(),
                [](const ValuePtr& a, const ValuePtr& b) {
                    return a->compare(b) < 0;
                });
            lastResult_ = object;
            return;
        }
        if (node.method == "map") {
            if (args.empty() || !args[0]->isCallable()) {
                runtimeError("map() requires a function argument", node.location);
            }
            std::vector<ValuePtr> result;
            result.reserve(elems.size());
            for (auto& e : elems) {
                result.push_back(callFunction(args[0], {e}, node.location));
            }
            lastResult_ = Value::makeArray(std::move(result));
            return;
        }
        if (node.method == "filter") {
            if (args.empty() || !args[0]->isCallable()) {
                runtimeError("filter() requires a function argument", node.location);
            }
            std::vector<ValuePtr> result;
            for (auto& e : elems) {
                auto pred = callFunction(args[0], {e}, node.location);
                if (pred->isTruthy()) {
                    result.push_back(e);
                }
            }
            lastResult_ = Value::makeArray(std::move(result));
            return;
        }
        if (node.method == "fold") {
            if (args.size() < 2 || !args[1]->isCallable()) {
                runtimeError("fold() requires an initial value and a function", node.location);
            }
            auto acc = args[0];
            for (auto& e : elems) {
                acc = callFunction(args[1], {acc, e}, node.location);
            }
            lastResult_ = acc;
            return;
        }
    }

    // ── String methods ──────────────────────────────────────────────
    if (object->isString()) {
        auto& str = object->stringVal;

        if (node.method == "len" || node.method == "length") {
            lastResult_ = Value::makeInt(static_cast<int64_t>(str.size()));
            return;
        }
        if (node.method == "contains") {
            if (args.empty() || !args[0]->isString()) {
                runtimeError("contains() requires a string argument", node.location);
            }
            lastResult_ = Value::makeBool(str.find(args[0]->stringVal) != std::string::npos);
            return;
        }
        if (node.method == "split") {
            if (args.empty() || !args[0]->isString()) {
                runtimeError("split() requires a string separator", node.location);
            }
            std::vector<ValuePtr> parts;
            std::string sep = args[0]->stringVal;
            if (sep.empty()) {
                // Split into individual characters
                for (char c : str) {
                    parts.push_back(Value::makeString(std::string(1, c)));
                }
            } else {
                size_t start = 0;
                size_t pos;
                while ((pos = str.find(sep, start)) != std::string::npos) {
                    parts.push_back(Value::makeString(str.substr(start, pos - start)));
                    start = pos + sep.size();
                }
                parts.push_back(Value::makeString(str.substr(start)));
            }
            lastResult_ = Value::makeArray(std::move(parts));
            return;
        }
        if (node.method == "trim") {
            auto trimmed = str;
            trimmed.erase(0, trimmed.find_first_not_of(" \t\n\r"));
            trimmed.erase(trimmed.find_last_not_of(" \t\n\r") + 1);
            lastResult_ = Value::makeString(trimmed);
            return;
        }
        if (node.method == "toUpper") {
            std::string upper = str;
            std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
            lastResult_ = Value::makeString(upper);
            return;
        }
        if (node.method == "toLower") {
            std::string lower = str;
            std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
            lastResult_ = Value::makeString(lower);
            return;
        }
        if (node.method == "charAt") {
            if (args.empty() || !args[0]->isInt()) {
                runtimeError("charAt() requires an integer index", node.location);
            }
            int64_t idx = args[0]->intVal;
            if (idx < 0 || idx >= static_cast<int64_t>(str.size())) {
                runtimeError("charAt() index out of bounds", node.location);
            }
            lastResult_ = Value::makeChar(str[static_cast<size_t>(idx)]);
            return;
        }
        if (node.method == "substring") {
            if (args.size() < 2 || !args[0]->isInt() || !args[1]->isInt()) {
                runtimeError("substring() requires two integer arguments", node.location);
            }
            int64_t start = args[0]->intVal;
            int64_t end = args[1]->intVal;
            if (start < 0) start = 0;
            if (end > static_cast<int64_t>(str.size())) end = static_cast<int64_t>(str.size());
            if (start >= end) {
                lastResult_ = Value::makeString("");
                return;
            }
            lastResult_ = Value::makeString(
                str.substr(static_cast<size_t>(start),
                           static_cast<size_t>(end - start)));
            return;
        }
    }

    // ── Map methods ─────────────────────────────────────────────────
    if (object->isMap()) {
        auto& entries = object->mapVal->entries;

        if (node.method == "get") {
            if (args.empty()) runtimeError("get() requires a key argument", node.location);
            for (auto& [k, v] : entries) {
                if (k->equals(args[0])) {
                    lastResult_ = v;
                    return;
                }
            }
            lastResult_ = Value::makeNil();
            return;
        }
        if (node.method == "set") {
            if (args.size() < 2) runtimeError("set() requires key and value", node.location);
            for (auto& [k, v] : entries) {
                if (k->equals(args[0])) {
                    v = args[1];
                    lastResult_ = Value::makeVoid();
                    return;
                }
            }
            entries.emplace_back(args[0], args[1]);
            lastResult_ = Value::makeVoid();
            return;
        }
        if (node.method == "has") {
            if (args.empty()) runtimeError("has() requires a key argument", node.location);
            for (auto& [k, v] : entries) {
                if (k->equals(args[0])) {
                    lastResult_ = Value::makeBool(true);
                    return;
                }
            }
            lastResult_ = Value::makeBool(false);
            return;
        }
        if (node.method == "keys") {
            std::vector<ValuePtr> result;
            for (auto& [k, v] : entries) {
                result.push_back(k);
            }
            lastResult_ = Value::makeArray(std::move(result));
            return;
        }
        if (node.method == "values") {
            std::vector<ValuePtr> result;
            for (auto& [k, v] : entries) {
                result.push_back(v);
            }
            lastResult_ = Value::makeArray(std::move(result));
            return;
        }
        if (node.method == "len" || node.method == "length") {
            lastResult_ = Value::makeInt(static_cast<int64_t>(entries.size()));
            return;
        }
    }

    // Try to look up the method as a function in the environment
    // (for impl methods or standalone functions used as methods)
    if (environment->has(node.method)) {
        auto fn = environment->get(node.method);
        if (fn->isCallable()) {
            // Insert the object as the first argument
            std::vector<ValuePtr> allArgs;
            allArgs.push_back(object);
            allArgs.insert(allArgs.end(), args.begin(), args.end());
            lastResult_ = callFunction(fn, std::move(allArgs), node.location);
            return;
        }
    }

    runtimeError("Unknown method '" + node.method + "' on type '" +
                 object->typeName() + "'", node.location);
}

// ── Assignment ──────────────────────────────────────────────────────────

void Interpreter::visit(AssignExpr& node) {
    auto value = evaluate(*node.value);

    // Simple identifier assignment
    if (auto* ident = dynamic_cast<IdentifierExpr*>(node.target.get())) {
        environment->set(ident->name, value);
        lastResult_ = value;
        return;
    }

    // Member access assignment: obj.field = value
    if (auto* member = dynamic_cast<MemberAccessExpr*>(node.target.get())) {
        auto object = evaluate(*member->object);
        if (object->isStruct()) {
            auto it = object->structVal->fields.find(member->member);
            if (it != object->structVal->fields.end()) {
                it->second = value;
                lastResult_ = value;
                return;
            }
            runtimeError("Struct has no field '" + member->member + "'", node.location);
        }
        runtimeError("Cannot assign to member of non-struct type", node.location);
    }

    // Index assignment: arr[i] = value
    if (auto* index = dynamic_cast<IndexExpr*>(node.target.get())) {
        auto object = evaluate(*index->object);
        auto idx = evaluate(*index->index);

        if (object->isArray()) {
            if (!idx->isInt()) {
                runtimeError("Array index must be an integer", node.location);
            }
            auto& elems = object->arrayVal->elements;
            int64_t i = idx->intVal;
            if (i < 0) i += static_cast<int64_t>(elems.size());
            if (i < 0 || i >= static_cast<int64_t>(elems.size())) {
                runtimeError("Array index out of bounds", node.location);
            }
            elems[static_cast<size_t>(i)] = value;
            lastResult_ = value;
            return;
        }

        if (object->isMap()) {
            for (auto& [k, v] : object->mapVal->entries) {
                if (k->equals(idx)) {
                    v = value;
                    lastResult_ = value;
                    return;
                }
            }
            // Key not found — add new entry
            object->mapVal->entries.emplace_back(idx, value);
            lastResult_ = value;
            return;
        }

        runtimeError("Cannot index-assign into value of type '" +
                     object->typeName() + "'", node.location);
    }

    runtimeError("Invalid assignment target", node.location);
}

// ── Compound assignment ─────────────────────────────────────────────────

void Interpreter::visit(CompoundAssignExpr& node) {
    // Map compound op to binary op
    TokenType binOp;
    switch (node.op) {
        case TokenType::PlusEqual:       binOp = TokenType::Plus; break;
        case TokenType::MinusEqual:      binOp = TokenType::Minus; break;
        case TokenType::StarEqual:       binOp = TokenType::Star; break;
        case TokenType::SlashEqual:      binOp = TokenType::Slash; break;
        case TokenType::PercentEqual:    binOp = TokenType::Percent; break;
        case TokenType::AmpersandEqual:  binOp = TokenType::Ampersand; break;
        case TokenType::PipeEqual:       binOp = TokenType::Pipe; break;
        case TokenType::CaretEqual:      binOp = TokenType::Caret; break;
        case TokenType::ShiftLeftEqual:  binOp = TokenType::ShiftLeft; break;
        case TokenType::ShiftRightEqual: binOp = TokenType::ShiftRight; break;
        default:
            runtimeError("Unknown compound assignment operator", node.location);
    }

    // Get current value
    ValuePtr current;
    if (auto* ident = dynamic_cast<IdentifierExpr*>(node.target.get())) {
        current = environment->get(ident->name);
    } else if (auto* member = dynamic_cast<MemberAccessExpr*>(node.target.get())) {
        auto obj = evaluate(*member->object);
        if (obj->isStruct()) {
            auto it = obj->structVal->fields.find(member->member);
            if (it != obj->structVal->fields.end()) {
                current = it->second;
            } else {
                runtimeError("Struct has no field '" + member->member + "'", node.location);
            }
        } else {
            runtimeError("Cannot access member of non-struct type", node.location);
        }
    } else if (auto* index = dynamic_cast<IndexExpr*>(node.target.get())) {
        auto obj = evaluate(*index->object);
        auto idx = evaluate(*index->index);
        if (obj->isArray() && idx->isInt()) {
            auto& elems = obj->arrayVal->elements;
            int64_t i = idx->intVal;
            if (i < 0) i += static_cast<int64_t>(elems.size());
            if (i >= 0 && i < static_cast<int64_t>(elems.size())) {
                current = elems[static_cast<size_t>(i)];
            } else {
                runtimeError("Array index out of bounds", node.location);
            }
        } else {
            runtimeError("Invalid compound assignment target", node.location);
        }
    } else {
        runtimeError("Invalid compound assignment target", node.location);
    }

    auto rhs = evaluate(*node.value);

    // Compute the new value using the binary operation
    // Create a temporary BinaryExpr-like computation
    ValuePtr newVal;
    switch (binOp) {
        case TokenType::Plus:
            if (current->isInt() && rhs->isInt())
                newVal = Value::makeInt(current->intVal + rhs->intVal);
            else if (current->isNumeric() && rhs->isNumeric())
                newVal = Value::makeFloat(current->toFloat() + rhs->toFloat());
            else if (current->isString())
                newVal = Value::makeString(current->stringVal + rhs->toString());
            else
                runtimeError("Invalid operands for '+='", node.location);
            break;
        case TokenType::Minus:
            if (current->isInt() && rhs->isInt())
                newVal = Value::makeInt(current->intVal - rhs->intVal);
            else if (current->isNumeric() && rhs->isNumeric())
                newVal = Value::makeFloat(current->toFloat() - rhs->toFloat());
            else
                runtimeError("Invalid operands for '-='", node.location);
            break;
        case TokenType::Star:
            if (current->isInt() && rhs->isInt())
                newVal = Value::makeInt(current->intVal * rhs->intVal);
            else if (current->isNumeric() && rhs->isNumeric())
                newVal = Value::makeFloat(current->toFloat() * rhs->toFloat());
            else
                runtimeError("Invalid operands for '*='", node.location);
            break;
        case TokenType::Slash:
            if (current->isInt() && rhs->isInt()) {
                if (rhs->intVal == 0) runtimeError("Division by zero", node.location);
                newVal = Value::makeInt(current->intVal / rhs->intVal);
            } else if (current->isNumeric() && rhs->isNumeric()) {
                if (rhs->toFloat() == 0.0) runtimeError("Division by zero", node.location);
                newVal = Value::makeFloat(current->toFloat() / rhs->toFloat());
            } else {
                runtimeError("Invalid operands for '/='", node.location);
            }
            break;
        case TokenType::Percent:
            if (current->isInt() && rhs->isInt()) {
                if (rhs->intVal == 0) runtimeError("Modulo by zero", node.location);
                newVal = Value::makeInt(current->intVal % rhs->intVal);
            } else {
                runtimeError("Invalid operands for '%='", node.location);
            }
            break;
        case TokenType::Ampersand:
            if (current->isInt() && rhs->isInt())
                newVal = Value::makeInt(current->intVal & rhs->intVal);
            else
                runtimeError("Invalid operands for '&='", node.location);
            break;
        case TokenType::Pipe:
            if (current->isInt() && rhs->isInt())
                newVal = Value::makeInt(current->intVal | rhs->intVal);
            else
                runtimeError("Invalid operands for '|='", node.location);
            break;
        case TokenType::Caret:
            if (current->isInt() && rhs->isInt())
                newVal = Value::makeInt(current->intVal ^ rhs->intVal);
            else
                runtimeError("Invalid operands for '^='", node.location);
            break;
        case TokenType::ShiftLeft:
            if (current->isInt() && rhs->isInt())
                newVal = Value::makeInt(current->intVal << rhs->intVal);
            else
                runtimeError("Invalid operands for '<<='", node.location);
            break;
        case TokenType::ShiftRight:
            if (current->isInt() && rhs->isInt())
                newVal = Value::makeInt(current->intVal >> rhs->intVal);
            else
                runtimeError("Invalid operands for '>>='", node.location);
            break;
        default:
            runtimeError("Unknown compound assignment operator", node.location);
    }

    // Assign the new value back
    if (auto* ident = dynamic_cast<IdentifierExpr*>(node.target.get())) {
        environment->set(ident->name, newVal);
    } else if (auto* member = dynamic_cast<MemberAccessExpr*>(node.target.get())) {
        auto obj = evaluate(*member->object);
        obj->structVal->fields[member->member] = newVal;
    } else if (auto* index = dynamic_cast<IndexExpr*>(node.target.get())) {
        auto obj = evaluate(*index->object);
        auto idx = evaluate(*index->index);
        if (obj->isArray() && idx->isInt()) {
            int64_t i = idx->intVal;
            if (i < 0) i += static_cast<int64_t>(obj->arrayVal->elements.size());
            obj->arrayVal->elements[static_cast<size_t>(i)] = newVal;
        }
    }

    lastResult_ = newVal;
}

// ── Compound literals ───────────────────────────────────────────────────

void Interpreter::visit(ArrayLiteral& node) {
    std::vector<ValuePtr> elements;
    elements.reserve(node.elements.size());
    for (auto& elem : node.elements) {
        elements.push_back(evaluate(*elem));
    }
    lastResult_ = Value::makeArray(std::move(elements));
}

void Interpreter::visit(MapLiteral& node) {
    std::vector<std::pair<ValuePtr, ValuePtr>> entries;
    entries.reserve(node.entries.size());
    for (auto& [key, val] : node.entries) {
        entries.emplace_back(evaluate(*key), evaluate(*val));
    }
    lastResult_ = Value::makeMap(std::move(entries));
}

void Interpreter::visit(TupleLiteral& node) {
    std::vector<ValuePtr> elements;
    elements.reserve(node.elements.size());
    for (auto& elem : node.elements) {
        elements.push_back(evaluate(*elem));
    }
    lastResult_ = Value::makeTuple(std::move(elements));
}

void Interpreter::visit(StructLiteral& node) {
    std::unordered_map<std::string, ValuePtr> fields;
    for (auto& [name, expr] : node.fields) {
        fields[name] = evaluate(*expr);
    }
    lastResult_ = Value::makeStruct(node.name, std::move(fields));
}

// ── Lambda ──────────────────────────────────────────────────────────────

void Interpreter::visit(LambdaExpr& node) {
    auto callable = std::make_shared<NyxCallable>();
    callable->name = "<lambda>";
    callable->lambda = &node;
    callable->closure = environment;
    callable->arity = static_cast<int>(node.params.size());

    for (auto& param : node.params) {
        callable->paramNames.push_back(param.name);
        callable->paramMutable.push_back(false);
    }

    lastResult_ = Value::makeFunction(std::move(callable));
}

// ── If expression ───────────────────────────────────────────────────────

void Interpreter::visit(IfExpr& node) {
    auto condition = evaluate(*node.condition);

    if (condition->isTruthy()) {
        lastResult_ = evaluate(*node.thenBranch);
    } else if (node.elseBranch) {
        lastResult_ = evaluate(*node.elseBranch);
    } else {
        lastResult_ = Value::makeNil();
    }
}

// ── Match expression ────────────────────────────────────────────────────

void Interpreter::visit(MatchExpr& node) {
    auto subject = evaluate(*node.subject);

    for (auto& arm : node.arms) {
        auto matchEnv = std::make_shared<Environment>(environment);

        if (matchPattern(*arm.pattern, subject, matchEnv)) {
            // Check guard
            if (arm.guard) {
                auto previous = environment;
                environment = matchEnv;
                auto guardVal = evaluate(*arm.guard);
                environment = previous;
                if (!guardVal->isTruthy()) {
                    continue;
                }
            }

            auto previous = environment;
            environment = matchEnv;
            lastResult_ = evaluate(*arm.body);
            environment = previous;
            return;
        }
    }

    // No arm matched
    lastResult_ = Value::makeNil();
}

// ── Block expression ────────────────────────────────────────────────────

void Interpreter::visit(BlockExpr& node) {
    auto blockEnv = std::make_shared<Environment>(environment);
    auto previous = environment;
    environment = blockEnv;

    try {
        for (auto& stmt : node.statements) {
            stmt->accept(*this);
        }

        if (node.finalExpr) {
            lastResult_ = evaluate(*node.finalExpr);
        } else {
            lastResult_ = Value::makeVoid();
        }
    } catch (...) {
        environment = previous;
        throw;
    }

    environment = previous;
}

// ── Range expression ────────────────────────────────────────────────────

void Interpreter::visit(RangeExpr& node) {
    auto startVal = evaluate(*node.start);
    auto endVal = evaluate(*node.end);

    if (!startVal->isInt() || !endVal->isInt()) {
        runtimeError("Range bounds must be integers", node.location);
    }

    int64_t start = startVal->intVal;
    int64_t end = endVal->intVal;

    std::vector<ValuePtr> elements;
    if (node.inclusive) {
        for (int64_t i = start; i <= end; ++i) {
            elements.push_back(Value::makeInt(i));
        }
    } else {
        for (int64_t i = start; i < end; ++i) {
            elements.push_back(Value::makeInt(i));
        }
    }

    lastResult_ = Value::makeArray(std::move(elements));
}

// ── Spread expression ───────────────────────────────────────────────────

void Interpreter::visit(SpreadExpr& node) {
    // Spread is typically handled by the containing context (array literal, call)
    // For now, just evaluate the inner expression
    lastResult_ = evaluate(*node.expr);
}

// ── Try expression ──────────────────────────────────────────────────────

void Interpreter::visit(TryExpr& node) {
    try {
        lastResult_ = evaluate(*node.tryBody);
    } catch (ThrowSignal& thrown) {
        // Try each catch clause
        for (auto& clause : node.catches) {
            auto catchEnv = std::make_shared<Environment>(environment);
            if (matchPattern(*clause.pattern, thrown.value, catchEnv)) {
                auto previous = environment;
                environment = catchEnv;
                try {
                    lastResult_ = evaluate(*clause.body);
                } catch (...) {
                    environment = previous;
                    throw;
                }
                environment = previous;
                return;
            }
        }
        // No catch matched — re-throw
        throw;
    }
}

// ── Pipe expression ─────────────────────────────────────────────────────

void Interpreter::visit(PipeExpr& node) {
    auto leftVal = evaluate(*node.left);
    auto rightVal = evaluate(*node.right);

    if (!rightVal->isCallable()) {
        runtimeError("Right side of pipe must be a function", node.location);
    }

    lastResult_ = callFunction(rightVal, {leftVal}, node.location);
}

// ── Cast expression ─────────────────────────────────────────────────────

void Interpreter::visit(CastExpr& node) {
    auto value = evaluate(*node.expr);

    // Get the target type name
    if (auto* simple = dynamic_cast<SimpleType*>(node.targetType.get())) {
        const auto& typeName = simple->name;

        if (typeName == "int") {
            if (value->isInt()) { lastResult_ = value; return; }
            if (value->isFloat()) { lastResult_ = Value::makeInt(static_cast<int64_t>(value->floatVal)); return; }
            if (value->isBool()) { lastResult_ = Value::makeInt(value->boolVal ? 1 : 0); return; }
            if (value->isString()) {
                try { lastResult_ = Value::makeInt(std::stoll(value->stringVal)); return; }
                catch (...) { runtimeError("Cannot cast string to int", node.location); }
            }
            if (value->isChar()) { lastResult_ = Value::makeInt(static_cast<int64_t>(value->charVal)); return; }
        }
        if (typeName == "float") {
            if (value->isFloat()) { lastResult_ = value; return; }
            if (value->isInt()) { lastResult_ = Value::makeFloat(static_cast<double>(value->intVal)); return; }
            if (value->isBool()) { lastResult_ = Value::makeFloat(value->boolVal ? 1.0 : 0.0); return; }
            if (value->isString()) {
                try { lastResult_ = Value::makeFloat(std::stod(value->stringVal)); return; }
                catch (...) { runtimeError("Cannot cast string to float", node.location); }
            }
        }
        if (typeName == "string") {
            lastResult_ = Value::makeString(value->toString());
            return;
        }
        if (typeName == "bool") {
            lastResult_ = Value::makeBool(value->isTruthy());
            return;
        }
        if (typeName == "char") {
            if (value->isChar()) { lastResult_ = value; return; }
            if (value->isInt()) { lastResult_ = Value::makeChar(static_cast<char>(value->intVal)); return; }
            if (value->isString() && value->stringVal.size() == 1) {
                lastResult_ = Value::makeChar(value->stringVal[0]);
                return;
            }
        }
    }

    // If we can't cast, just return the value as-is (runtime type erasure)
    lastResult_ = value;
}

// ═══════════════════════════════════════════════════════════════════════════
// Statement visitors
// ═══════════════════════════════════════════════════════════════════════════

void Interpreter::visit(ExpressionStmt& node) {
    evaluate(*node.expression);
}

void Interpreter::visit(LetStmt& node) {
    ValuePtr value;
    if (node.initializer) {
        value = evaluate(*node.initializer);
    } else {
        value = Value::makeNil();
    }

    // Bind the pattern
    matchPattern(*node.pattern, value, environment);

    // If the let is mutable, we need to re-define with mutability
    // The matchPattern already defines variables, but we need to handle
    // the isMutable flag from the LetStmt
    if (node.isMutable) {
        if (auto* ident = dynamic_cast<IdentifierPattern*>(node.pattern.get())) {
            // Re-define with mutability flag
            environment->define(ident->name, value, true);
        }
        // For tuple/struct patterns, the individual bindings are already set
        // by matchPattern — we'd need to walk the pattern to set mutability.
        // For simplicity, handle the common case (identifier pattern).
    }

    lastResult_ = Value::makeVoid();
}

void Interpreter::visit(ReturnStmt& node) {
    ValuePtr value;
    if (node.value) {
        value = evaluate(*node.value);
    } else {
        value = Value::makeVoid();
    }
    throw ReturnSignal{value};
}

void Interpreter::visit(BreakStmt& node) {
    ValuePtr value;
    if (node.value) {
        value = evaluate(*node.value);
    } else {
        value = Value::makeNil();
    }
    throw BreakSignal{node.label, value};
}

void Interpreter::visit(ContinueStmt& node) {
    throw ContinueSignal{node.label};
}

void Interpreter::visit(WhileStmt& node) {
    while (true) {
        auto cond = evaluate(*node.condition);
        if (!cond->isTruthy()) break;

        try {
            node.body->accept(*this);
        } catch (BreakSignal&) {
            break;
        } catch (ContinueSignal&) {
            continue;
        }
    }
    lastResult_ = Value::makeVoid();
}

void Interpreter::visit(ForStmt& node) {
    auto iterable = evaluate(*node.iterable);

    if (iterable->isArray()) {
        for (auto& elem : iterable->arrayVal->elements) {
            auto loopEnv = std::make_shared<Environment>(environment);
            matchPattern(*node.pattern, elem, loopEnv);

            auto previous = environment;
            environment = loopEnv;
            try {
                node.body->accept(*this);
            } catch (BreakSignal&) {
                environment = previous;
                break;
            } catch (ContinueSignal&) {
                environment = previous;
                continue;
            } catch (...) {
                environment = previous;
                throw;
            }
            environment = previous;
        }
    } else if (iterable->isString()) {
        for (char c : iterable->stringVal) {
            auto loopEnv = std::make_shared<Environment>(environment);
            matchPattern(*node.pattern, Value::makeChar(c), loopEnv);

            auto previous = environment;
            environment = loopEnv;
            try {
                node.body->accept(*this);
            } catch (BreakSignal&) {
                environment = previous;
                break;
            } catch (ContinueSignal&) {
                environment = previous;
                continue;
            } catch (...) {
                environment = previous;
                throw;
            }
            environment = previous;
        }
    } else if (iterable->isMap()) {
        for (auto& [k, v] : iterable->mapVal->entries) {
            auto loopEnv = std::make_shared<Environment>(environment);
            // For maps, iterate as tuples of (key, value)
            auto pair = Value::makeTuple({k, v});
            matchPattern(*node.pattern, pair, loopEnv);

            auto previous = environment;
            environment = loopEnv;
            try {
                node.body->accept(*this);
            } catch (BreakSignal&) {
                environment = previous;
                break;
            } catch (ContinueSignal&) {
                environment = previous;
                continue;
            } catch (...) {
                environment = previous;
                throw;
            }
            environment = previous;
        }
    } else {
        runtimeError("Cannot iterate over value of type '" + iterable->typeName() + "'",
                     node.location);
    }

    lastResult_ = Value::makeVoid();
}

void Interpreter::visit(LoopStmt& node) {
    while (true) {
        try {
            node.body->accept(*this);
        } catch (BreakSignal& brk) {
            if (!brk.label.empty() && brk.label != node.label) {
                throw;  // Propagate to outer loop with matching label
            }
            if (brk.value) {
                lastResult_ = brk.value;
            } else {
                lastResult_ = Value::makeNil();
            }
            return;
        } catch (ContinueSignal& cont) {
            if (!cont.label.empty() && cont.label != node.label) {
                throw;  // Propagate to outer loop with matching label
            }
            continue;
        }
    }
}

void Interpreter::visit(ParForStmt& node) {
    // Parallel for loop - for now, execute sequentially like regular for loop
    // TODO: Implement actual parallel execution with threads/tasks
    auto iterable = evaluate(*node.iterable);
    
    if (iterable->isArray()) {
        for (auto& elem : iterable->arrayVal->elements) {
            auto loopEnv = std::make_shared<Environment>(environment);
            matchPattern(*node.pattern, elem, loopEnv);
            
            auto previous = environment;
            environment = loopEnv;
            try {
                node.body->accept(*this);
            } catch (BreakSignal&) {
                environment = previous;
                break;
            } catch (ContinueSignal&) {
                environment = previous;
                continue;
            } catch (...) {
                environment = previous;
                throw;
            }
            environment = previous;
        }
    } else {
        runtimeError("Cannot iterate over value of type '" + iterable->typeName() + "'",
                     node.location);
    }
    
    lastResult_ = Value::makeVoid();
}

void Interpreter::visit(ThrowStmt& node) {
    auto value = evaluate(*node.value);
    throw ThrowSignal{value, node.location};
}

// ═══════════════════════════════════════════════════════════════════════════
// Declaration visitors
// ═══════════════════════════════════════════════════════════════════════════

void Interpreter::visit(FunctionDecl& node) {
    auto callable = std::make_shared<NyxCallable>();
    callable->name = node.name;
    callable->declaration = &node;
    callable->closure = environment;
    callable->arity = static_cast<int>(node.params.size());

    for (auto& param : node.params) {
        callable->paramNames.push_back(param.name);
        callable->paramMutable.push_back(param.isMutable);
    }

    // Count required params (those without defaults)
    int requiredParams = 0;
    for (auto& param : node.params) {
        if (!param.defaultValue) {
            ++requiredParams;
        }
    }
    // If there are default params, set arity to -1 (variadic-like)
    // to allow flexible argument counts
    if (requiredParams < static_cast<int>(node.params.size())) {
        callable->arity = -1;
    }

    auto fnVal = Value::makeFunction(std::move(callable));
    environment->define(node.name, fnVal, false);
}

void Interpreter::visit(StructDecl& node) {
    // Register a constructor function for the struct
    std::string structName = node.name;
    std::vector<std::string> fieldNames;
    for (auto& field : node.fields) {
        fieldNames.push_back(field.name);
    }

    auto constructor = Value::makeBuiltin(structName,
        static_cast<int>(fieldNames.size()),
        [structName, fieldNames](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
            std::unordered_map<std::string, ValuePtr> fields;
            for (size_t i = 0; i < fieldNames.size() && i < args.size(); ++i) {
                fields[fieldNames[i]] = args[i];
            }
            return Value::makeStruct(structName, std::move(fields));
        });

    environment->define(node.name, constructor, false);
}

void Interpreter::visit(EnumDecl& node) {
    std::string enumName = node.name;

    for (auto& variant : node.variants) {
        std::string variantName = variant.name;

        if (variant.tupleFields.empty() && variant.structFields.empty()) {
            // Unit variant — register as a constant value
            auto val = Value::makeEnumVariant(enumName, variantName);
            environment->define(variantName, val, false);
        } else if (!variant.tupleFields.empty()) {
            // Tuple variant — register as a constructor function
            int arity = static_cast<int>(variant.tupleFields.size());
            auto constructor = Value::makeBuiltin(variantName, arity,
                [enumName, variantName](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
                    return Value::makeEnumVariant(enumName, variantName, std::move(args));
                });
            environment->define(variantName, constructor, false);
        } else {
            // Struct variant — register as a constructor function
            std::vector<std::string> fieldNames;
            for (auto& field : variant.structFields) {
                fieldNames.push_back(field.name);
            }
            int arity = static_cast<int>(fieldNames.size());
            auto constructor = Value::makeBuiltin(variantName, arity,
                [enumName, variantName, fieldNames](Interpreter&, std::vector<ValuePtr> args) -> ValuePtr {
                    std::unordered_map<std::string, ValuePtr> structValues;
                    for (size_t i = 0; i < fieldNames.size() && i < args.size(); ++i) {
                        structValues[fieldNames[i]] = args[i];
                    }
                    return Value::makeEnumVariant(enumName, variantName, {}, std::move(structValues));
                });
            environment->define(variantName, constructor, false);
        }
    }
}

void Interpreter::visit(TraitDecl& node) {
    // Traits are a compile-time concept; at runtime we just note the declaration
    // For now, store trait methods as functions if they have default implementations
    for (auto& method : node.methods) {
        if (method->body) {
            // Register default implementation with a qualified name
            std::string qualName = node.name + "::" + method->name;
            auto callable = std::make_shared<NyxCallable>();
            callable->name = qualName;
            callable->declaration = method.get();
            callable->closure = environment;
            callable->arity = static_cast<int>(method->params.size());
            for (auto& param : method->params) {
                callable->paramNames.push_back(param.name);
                callable->paramMutable.push_back(param.isMutable);
            }
            environment->define(qualName, Value::makeFunction(std::move(callable)), false);
        }
    }
}

void Interpreter::visit(ImplDecl& node) {
    // Register each method in the environment
    for (auto& method : node.methods) {
        // Get the type name for qualified method names
        std::string typeName;
        if (auto* simple = dynamic_cast<SimpleType*>(node.targetType.get())) {
            typeName = simple->name;
        }

        // Register with qualified name (Type::method)
        if (!typeName.empty()) {
            std::string qualName = typeName + "::" + method->name;
            auto callable = std::make_shared<NyxCallable>();
            callable->name = qualName;
            callable->declaration = method.get();
            callable->closure = environment;
            callable->arity = static_cast<int>(method->params.size());
            for (auto& param : method->params) {
                callable->paramNames.push_back(param.name);
                callable->paramMutable.push_back(param.isMutable);
            }
            environment->define(qualName, Value::makeFunction(std::move(callable)), false);
        }

        // Also register with just the method name for simple method dispatch
        method->accept(*this);
    }
}

void Interpreter::visit(TypeAliasDecl& node) {
    // Type aliases are a compile-time concept; nothing to do at runtime
    (void)node;
}

void Interpreter::visit(ModuleDecl& node) {
    // Create a new scope for the module
    auto moduleEnv = std::make_shared<Environment>(environment);
    auto previous = environment;
    environment = moduleEnv;

    try {
        for (auto& stmt : node.body) {
            stmt->accept(*this);
        }
    } catch (...) {
        environment = previous;
        throw;
    }

    environment = previous;

    // Optionally, we could store the module environment for later access
    // For now, module declarations just execute their body in a nested scope
}

void Interpreter::visit(UseDecl& node) {
    // Use declarations are a compile-time/module-system concept
    // At runtime, we could try to resolve the path and import bindings
    // For now, this is a no-op
    (void)node;
}

void Interpreter::visit(ConstDecl& node) {
    auto value = evaluate(*node.value);
    environment->define(node.name, value, false);  // Constants are immutable
}

// ═══════════════════════════════════════════════════════════════════════════
// Pattern visitors (used when patterns are visited directly via accept)
// ═══════════════════════════════════════════════════════════════════════════

void Interpreter::visit(LiteralPattern& node) {
    // When visited directly, evaluate the literal
    lastResult_ = evaluate(*node.literal);
}

void Interpreter::visit(IdentifierPattern& node) {
    // Stub — pattern matching is handled by matchPattern()
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(WildcardPattern& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(TuplePattern& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(StructPattern& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(EnumPattern& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(OrPattern& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(RangePattern& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

// ═══════════════════════════════════════════════════════════════════════════
// Type annotation visitors (no-ops at runtime)
// ═══════════════════════════════════════════════════════════════════════════

void Interpreter::visit(SimpleType& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(ArrayType& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(TupleType& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(FunctionType& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(OptionalType& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

void Interpreter::visit(GenericType& node) {
    (void)node;
    lastResult_ = Value::makeNil();
}

} // namespace nyx
