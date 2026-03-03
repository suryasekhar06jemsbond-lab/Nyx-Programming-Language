#include "semantic_analyzer.h"
#include "../lexer/token.h"
#include <cassert>

namespace nyx {

// ── Constructor & entry point ───────────────────────────────────────────────

SemanticAnalyzer::SemanticAnalyzer(DiagnosticEngine& diagnostics)
    : diag_(diagnostics) {}

void SemanticAnalyzer::analyze(Program& program) {
    registerBuiltins();

    // First pass: register all top-level type declarations (struct, enum, trait)
    // so they can be referenced before their definition.
    for (auto& stmt : program.statements) {
        if (auto* sd = dynamic_cast<StructDecl*>(stmt.get())) {
            // Pre-register struct name as a type
            std::unordered_map<std::string, TypePtr> fields;
            auto structType = Type::makeStruct(sd->name, fields);
            Symbol sym(sd->name, structType, false, sd->location);
            sym.isType = true;
            symbols_.declare(sd->name, sym);
        } else if (auto* ed = dynamic_cast<EnumDecl*>(stmt.get())) {
            auto enumType = Type::makeEnum(ed->name);
            Symbol sym(ed->name, enumType, false, ed->location);
            sym.isType = true;
            symbols_.declare(ed->name, sym);
        } else if (auto* td = dynamic_cast<TraitDecl*>(stmt.get())) {
            auto traitType = Type::makeTrait(td->name);
            Symbol sym(td->name, traitType, false, td->location);
            sym.isType = true;
            symbols_.declare(td->name, sym);
        } else if (auto* fd = dynamic_cast<FunctionDecl*>(stmt.get())) {
            // Pre-register function so it can be called before definition
            std::vector<TypePtr> paramTypes;
            for (auto& param : fd->params) {
                if (param.type) {
                    paramTypes.push_back(resolveTypeAnnotation(param.type.get()));
                } else {
                    paramTypes.push_back(Type::makeError());
                }
            }
            TypePtr retType = fd->returnType
                ? resolveTypeAnnotation(fd->returnType.get())
                : Type::makeVoid();
            auto fnType = Type::makeFunction(std::move(paramTypes), retType);
            Symbol sym(fd->name, fnType, false, fd->location);
            sym.isFunction = true;
            symbols_.declare(fd->name, sym);
        }
    }

    // Second pass: full analysis
    for (auto& stmt : program.statements) {
        stmt->accept(*this);
    }
}

// ── Internal helpers ────────────────────────────────────────────────────────

void SemanticAnalyzer::setType(ASTNode* node, TypePtr type) {
    typeMap_[node] = std::move(type);
}

TypePtr SemanticAnalyzer::getType(ASTNode* node) const {
    auto it = typeMap_.find(node);
    if (it != typeMap_.end()) return it->second;
    return Type::makeError();
}

TypePtr SemanticAnalyzer::inferType(Expr* expr) {
    if (!expr) return Type::makeVoid();
    expr->accept(*this);
    return getType(expr);
}

void SemanticAnalyzer::typeError(const std::string& msg, const SourceLocation& loc) {
    diag_.report(DiagnosticLevel::Error, msg, loc);
}

void SemanticAnalyzer::nameError(const std::string& msg, const SourceLocation& loc) {
    diag_.report(DiagnosticLevel::Error, msg, loc);
}

void SemanticAnalyzer::error(const std::string& msg, const SourceLocation& loc) {
    diag_.report(DiagnosticLevel::Error, msg, loc);
}

void SemanticAnalyzer::warning(const std::string& msg, const SourceLocation& loc) {
    diag_.report(DiagnosticLevel::Warning, msg, loc);
}

// ── Type annotation resolution ──────────────────────────────────────────────

TypePtr SemanticAnalyzer::resolveTypeAnnotation(TypeAnnotation* annotation) {
    if (!annotation) return Type::makeError();

    // Visit the annotation node — this will set its type in the typeMap_
    annotation->accept(*this);
    return getType(annotation);
}

// ── Built-in registration ───────────────────────────────────────────────────

void SemanticAnalyzer::registerBuiltins() {
    SourceLocation builtinLoc;  // Default (invalid) location for builtins

    // Register built-in types as type symbols
    auto registerType = [&](const std::string& name, TypePtr type) {
        Symbol sym(name, type, false, builtinLoc);
        sym.isType = true;
        symbols_.declare(name, sym);
    };

    registerType("int", Type::makeInt());
    registerType("float", Type::makeFloat());
    registerType("bool", Type::makeBool());
    registerType("string", Type::makeString());
    registerType("char", Type::makeChar());
    registerType("void", Type::makeVoid());

    // Register built-in functions
    auto registerFn = [&](const std::string& name, std::vector<TypePtr> params, TypePtr ret) {
        auto fnType = Type::makeFunction(std::move(params), std::move(ret));
        Symbol sym(name, fnType, false, builtinLoc);
        sym.isFunction = true;
        symbols_.declare(name, sym);
    };

    // println(value: string) -> void
    registerFn("println", {Type::makeString()}, Type::makeVoid());
    // print(value: string) -> void
    registerFn("print", {Type::makeString()}, Type::makeVoid());
    // toString(value: any) -> string  — we use Error as "any" placeholder
    registerFn("toString", {Type::makeError()}, Type::makeString());
    // readLine() -> string
    registerFn("readLine", {}, Type::makeString());
    // len(collection: any) -> int
    registerFn("len", {Type::makeError()}, Type::makeInt());
    // typeof(value: any) -> string
    registerFn("typeof", {Type::makeError()}, Type::makeString());
}

// ── Pattern binding ─────────────────────────────────────────────────────────

void SemanticAnalyzer::bindPattern(Pattern* pattern, TypePtr type, bool isMutable) {
    if (!pattern) return;

    if (auto* ip = dynamic_cast<IdentifierPattern*>(pattern)) {
        Symbol sym(ip->name, type, ip->isMutable || isMutable, ip->location);
        if (!symbols_.declare(ip->name, sym)) {
            nameError("redeclaration of '" + ip->name + "'", ip->location);
        }
    } else if (auto* wp = dynamic_cast<WildcardPattern*>(pattern)) {
        // Wildcard binds nothing
        (void)wp;
    } else if (auto* tp = dynamic_cast<TuplePattern*>(pattern)) {
        if (type && type->kind == TypeKind::Tuple) {
            for (size_t i = 0; i < tp->elements.size(); ++i) {
                TypePtr elemType = (i < type->typeArgs.size())
                    ? type->typeArgs[i]
                    : Type::makeError();
                bindPattern(tp->elements[i].get(), elemType, isMutable);
            }
        } else {
            // Type mismatch or unknown — bind all as error
            for (auto& elem : tp->elements) {
                bindPattern(elem.get(), Type::makeError(), isMutable);
            }
        }
    } else if (auto* sp = dynamic_cast<StructPattern*>(pattern)) {
        // Look up the struct type
        auto resolved = symbols_.resolve(sp->structName);
        TypePtr structType = (resolved && resolved->isType) ? resolved->type : Type::makeError();
        for (auto& [fieldName, fieldPat] : sp->fields) {
            TypePtr fieldType = Type::makeError();
            if (structType && structType->kind == TypeKind::Struct) {
                auto it = structType->fields.find(fieldName);
                if (it != structType->fields.end()) {
                    fieldType = it->second;
                }
            }
            bindPattern(fieldPat.get(), fieldType, isMutable);
        }
    } else if (auto* ep = dynamic_cast<EnumPattern*>(pattern)) {
        // Bind inner fields as error types for now (full enum variant resolution is complex)
        for (auto& field : ep->fields) {
            bindPattern(field.get(), Type::makeError(), isMutable);
        }
    } else if (auto* op = dynamic_cast<OrPattern*>(pattern)) {
        // All alternatives should bind the same names — bind with the given type
        for (auto& alt : op->alternatives) {
            bindPattern(alt.get(), type, isMutable);
        }
    } else if (auto* lp = dynamic_cast<LiteralPattern*>(pattern)) {
        // Literal patterns don't bind variables, but we type-check the literal
        if (lp->literal) {
            lp->literal->accept(*this);
        }
    } else if (auto* rp = dynamic_cast<RangePattern*>(pattern)) {
        // Range patterns don't bind variables
        if (rp->start) rp->start->accept(*this);
        if (rp->end) rp->end->accept(*this);
    }
}

// ── Binary operator checking ────────────────────────────────────────────────

void SemanticAnalyzer::checkBinaryOp(BinaryExpr& node, TypePtr leftType, TypePtr rightType) {
    if (!leftType || !rightType) {
        setType(&node, Type::makeError());
        return;
    }

    // Skip checking if either side is an error type
    if (leftType->isError() || rightType->isError()) {
        setType(&node, Type::makeError());
        return;
    }

    switch (node.op) {
        // Arithmetic: +, -, *, /, %
        case TokenType::Plus: {
            // String concatenation
            if (leftType->kind == TypeKind::String && rightType->kind == TypeKind::String) {
                setType(&node, Type::makeString());
                return;
            }
            // Numeric arithmetic
            if (leftType->isNumeric() && rightType->isNumeric()) {
                if (leftType->kind == TypeKind::Float || rightType->kind == TypeKind::Float) {
                    setType(&node, Type::makeFloat());
                } else {
                    setType(&node, Type::makeInt());
                }
                return;
            }
            typeError("operator '+' requires numeric or string operands, got '"
                      + leftType->toString() + "' and '" + rightType->toString() + "'",
                      node.location);
            setType(&node, Type::makeError());
            return;
        }

        case TokenType::Minus:
        case TokenType::Star:
        case TokenType::Slash:
        case TokenType::Percent: {
            if (leftType->isNumeric() && rightType->isNumeric()) {
                if (leftType->kind == TypeKind::Float || rightType->kind == TypeKind::Float) {
                    setType(&node, Type::makeFloat());
                } else {
                    setType(&node, Type::makeInt());
                }
                return;
            }
            typeError("operator '" + std::string(tokenTypeToString(node.op))
                      + "' requires numeric operands, got '"
                      + leftType->toString() + "' and '" + rightType->toString() + "'",
                      node.location);
            setType(&node, Type::makeError());
            return;
        }

        // Comparison: <, <=, >, >=
        case TokenType::Less:
        case TokenType::LessEqual:
        case TokenType::Greater:
        case TokenType::GreaterEqual: {
            if (leftType->isNumeric() && rightType->isNumeric()) {
                setType(&node, Type::makeBool());
                return;
            }
            typeError("operator '" + std::string(tokenTypeToString(node.op))
                      + "' requires numeric operands, got '"
                      + leftType->toString() + "' and '" + rightType->toString() + "'",
                      node.location);
            setType(&node, Type::makeError());
            return;
        }

        // Equality: ==, !=
        case TokenType::EqualEqual:
        case TokenType::BangEqual: {
            if (leftType->equals(rightType) ||
                (leftType->isNumeric() && rightType->isNumeric())) {
                setType(&node, Type::makeBool());
                return;
            }
            typeError("operator '" + std::string(tokenTypeToString(node.op))
                      + "' requires operands of the same type, got '"
                      + leftType->toString() + "' and '" + rightType->toString() + "'",
                      node.location);
            setType(&node, Type::makeError());
            return;
        }

        // Logical: and, or
        case TokenType::KwAnd:
        case TokenType::KwOr: {
            if (leftType->kind == TypeKind::Bool && rightType->kind == TypeKind::Bool) {
                setType(&node, Type::makeBool());
                return;
            }
            typeError("operator '" + std::string(tokenTypeToString(node.op))
                      + "' requires bool operands, got '"
                      + leftType->toString() + "' and '" + rightType->toString() + "'",
                      node.location);
            setType(&node, Type::makeError());
            return;
        }

        // Bitwise: &, |, ^, <<, >>
        case TokenType::Ampersand:
        case TokenType::Pipe:
        case TokenType::Caret:
        case TokenType::ShiftLeft:
        case TokenType::ShiftRight: {
            if (leftType->isIntegral() && rightType->isIntegral()) {
                setType(&node, Type::makeInt());
                return;
            }
            typeError("operator '" + std::string(tokenTypeToString(node.op))
                      + "' requires int operands, got '"
                      + leftType->toString() + "' and '" + rightType->toString() + "'",
                      node.location);
            setType(&node, Type::makeError());
            return;
        }

        // Null coalescing: ??
        case TokenType::DoubleQuestion: {
            // left ?? right: left must be optional, result is the inner type
            if (leftType->isOptional() && leftType->elementType) {
                if (rightType->isAssignableTo(leftType->elementType)) {
                    setType(&node, leftType->elementType);
                    return;
                }
            }
            // Fallback: result is the right type
            setType(&node, rightType);
            return;
        }

        default:
            setType(&node, Type::makeError());
            return;
    }
}

// ── Unary operator checking ─────────────────────────────────────────────────

void SemanticAnalyzer::checkUnaryOp(UnaryExpr& node, TypePtr operandType) {
    if (!operandType || operandType->isError()) {
        setType(&node, Type::makeError());
        return;
    }

    switch (node.op) {
        case TokenType::Minus: {
            if (operandType->isNumeric()) {
                setType(&node, operandType);
                return;
            }
            typeError("unary '-' requires a numeric operand, got '"
                      + operandType->toString() + "'", node.location);
            setType(&node, Type::makeError());
            return;
        }

        case TokenType::KwNot:
        case TokenType::Bang: {
            if (operandType->kind == TypeKind::Bool) {
                setType(&node, Type::makeBool());
                return;
            }
            typeError("unary 'not'/'!' requires a bool operand, got '"
                      + operandType->toString() + "'", node.location);
            setType(&node, Type::makeError());
            return;
        }

        case TokenType::Tilde: {
            if (operandType->isIntegral()) {
                setType(&node, Type::makeInt());
                return;
            }
            typeError("unary '~' requires an int operand, got '"
                      + operandType->toString() + "'", node.location);
            setType(&node, Type::makeError());
            return;
        }

        default:
            setType(&node, Type::makeError());
            return;
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// VISITOR IMPLEMENTATIONS — Expressions
// ═══════════════════════════════════════════════════════════════════════════

void SemanticAnalyzer::visit(NumberLiteral& node) {
    setType(&node, Type::makeInt());
}

void SemanticAnalyzer::visit(FloatLiteral& node) {
    setType(&node, Type::makeFloat());
}

void SemanticAnalyzer::visit(BoolLiteral& node) {
    setType(&node, Type::makeBool());
}

void SemanticAnalyzer::visit(StringLiteral& node) {
    setType(&node, Type::makeString());
}

void SemanticAnalyzer::visit(CharLiteral& node) {
    setType(&node, Type::makeChar());
}

void SemanticAnalyzer::visit(NilLiteral& node) {
    // nil has type Optional<never> — it's assignable to any optional
    setType(&node, Type::makeOptional(Type::makeNever()));
}

void SemanticAnalyzer::visit(IdentifierExpr& node) {
    checkBorrow(node.name, node.location);
    auto sym = symbols_.resolve(node.name);
    if (!sym) {
        nameError("use of undeclared identifier '" + node.name + "'", node.location);
        setType(&node, Type::makeError());
        return;
    }
    setType(&node, sym->type);
}

void SemanticAnalyzer::visit(BinaryExpr& node) {
    TypePtr leftType = inferType(node.left.get());
    TypePtr rightType = inferType(node.right.get());
    checkBinaryOp(node, leftType, rightType);
}

void SemanticAnalyzer::visit(UnaryExpr& node) {
    TypePtr operandType = inferType(node.operand.get());
    checkUnaryOp(node, operandType);
}

void SemanticAnalyzer::visit(CallExpr& node) {
    TypePtr calleeType = inferType(node.callee.get());

    // Type-check arguments
    std::vector<TypePtr> argTypes;
    for (auto& arg : node.arguments) {
        argTypes.push_back(inferType(arg.get()));
    }

    if (calleeType->isError()) {
        setType(&node, Type::makeError());
        return;
    }

    if (!calleeType->isCallable()) {
        typeError("expression is not callable; type is '" + calleeType->toString() + "'",
                  node.location);
        setType(&node, Type::makeError());
        return;
    }

    // Check argument count
    const auto& paramTypes = calleeType->typeArgs;

    // Allow built-in functions with Error param types to accept any argument
    bool isBuiltinVariadic = false;
    for (auto& pt : paramTypes) {
        if (pt->isError()) {
            isBuiltinVariadic = true;
            break;
        }
    }

    if (!isBuiltinVariadic && argTypes.size() != paramTypes.size()) {
        typeError("function expects " + std::to_string(paramTypes.size())
                  + " argument(s), but " + std::to_string(argTypes.size()) + " were provided",
                  node.location);
        setType(&node, calleeType->returnType ? calleeType->returnType : Type::makeError());
        return;
    }

    // Check argument types
    if (!isBuiltinVariadic) {
        for (size_t i = 0; i < argTypes.size(); ++i) {
            if (!argTypes[i]->isAssignableTo(paramTypes[i])) {
                typeError("argument " + std::to_string(i + 1) + " has type '"
                          + argTypes[i]->toString() + "', expected '"
                          + paramTypes[i]->toString() + "'",
                          node.arguments[i]->location);
            }
        }
    }

    setType(&node, calleeType->returnType ? calleeType->returnType : Type::makeVoid());
}

void SemanticAnalyzer::visit(IndexExpr& node) {
    TypePtr objectType = inferType(node.object.get());
    TypePtr indexType = inferType(node.index.get());

    if (objectType->isError()) {
        setType(&node, Type::makeError());
        return;
    }

    if (objectType->kind == TypeKind::Array) {
        if (!indexType->isIntegral()) {
            typeError("array index must be 'int', got '" + indexType->toString() + "'",
                      node.index->location);
        }
        setType(&node, objectType->elementType ? objectType->elementType : Type::makeError());
        return;
    }

    if (objectType->kind == TypeKind::Map) {
        // Map<K, V> — index type should match K, result is V
        if (objectType->typeArgs.size() >= 2) {
            setType(&node, objectType->typeArgs[1]);
        } else {
            setType(&node, Type::makeError());
        }
        return;
    }

    if (objectType->kind == TypeKind::Tuple) {
        // Tuple indexing — result type depends on the index value (static analysis limitation)
        // For now, return Error since we can't resolve constant indices easily
        setType(&node, Type::makeError());
        return;
    }

    if (objectType->kind == TypeKind::String) {
        if (!indexType->isIntegral()) {
            typeError("string index must be 'int', got '" + indexType->toString() + "'",
                      node.index->location);
        }
        setType(&node, Type::makeChar());
        return;
    }

    typeError("type '" + objectType->toString() + "' does not support indexing",
              node.location);
    setType(&node, Type::makeError());
}

void SemanticAnalyzer::visit(MemberAccessExpr& node) {
    TypePtr objectType = inferType(node.object.get());

    if (objectType->isError()) {
        setType(&node, Type::makeError());
        return;
    }

    if (objectType->kind == TypeKind::Struct) {
        auto it = objectType->fields.find(node.member);
        if (it != objectType->fields.end()) {
            setType(&node, it->second);
            return;
        }
        typeError("struct '" + objectType->name + "' has no field '" + node.member + "'",
                  node.location);
        setType(&node, Type::makeError());
        return;
    }

    if (objectType->kind == TypeKind::Tuple) {
        // Tuple field access like tuple.0, tuple.1
        // The member would be a numeric string
        try {
            size_t idx = std::stoul(node.member);
            if (idx < objectType->typeArgs.size()) {
                setType(&node, objectType->typeArgs[idx]);
                return;
            }
        } catch (...) {
            // Not a numeric index
        }
        typeError("tuple has no field '" + node.member + "'", node.location);
        setType(&node, Type::makeError());
        return;
    }

    // For other types, we can't resolve the member statically
    // This could be a method call resolved later or an enum variant
    typeError("type '" + objectType->toString() + "' has no member '" + node.member + "'",
              node.location);
    setType(&node, Type::makeError());
}

void SemanticAnalyzer::visit(MethodCallExpr& node) {
    TypePtr objectType = inferType(node.object.get());

    // Type-check arguments
    std::vector<TypePtr> argTypes;
    for (auto& arg : node.arguments) {
        argTypes.push_back(inferType(arg.get()));
    }

    if (objectType->isError()) {
        setType(&node, Type::makeError());
        return;
    }

    // Look up method in trait/impl methods
    if (objectType->kind == TypeKind::Struct || objectType->kind == TypeKind::Enum ||
        objectType->kind == TypeKind::Trait) {
        // Check methods registered on the type
        for (auto& method : objectType->methods) {
            if (method.name == node.method) {
                setType(&node, method.returnType ? method.returnType : Type::makeVoid());
                return;
            }
        }
    }

    // Built-in methods for common types
    if (objectType->kind == TypeKind::String) {
        // Common string methods
        if (node.method == "len" || node.method == "length") {
            setType(&node, Type::makeInt());
            return;
        }
        if (node.method == "contains" || node.method == "starts_with" ||
            node.method == "ends_with" || node.method == "is_empty") {
            setType(&node, Type::makeBool());
            return;
        }
        if (node.method == "to_uppercase" || node.method == "to_lowercase" ||
            node.method == "trim" || node.method == "substr" || node.method == "replace") {
            setType(&node, Type::makeString());
            return;
        }
    }

    if (objectType->kind == TypeKind::Array) {
        if (node.method == "len" || node.method == "length") {
            setType(&node, Type::makeInt());
            return;
        }
        if (node.method == "push" || node.method == "pop" || node.method == "remove") {
            setType(&node, Type::makeVoid());
            return;
        }
        if (node.method == "contains") {
            setType(&node, Type::makeBool());
            return;
        }
        if (node.method == "is_empty") {
            setType(&node, Type::makeBool());
            return;
        }
    }

    // Can't resolve method — report as error but don't crash
    typeError("type '" + objectType->toString() + "' has no method '" + node.method + "'",
              node.location);
    setType(&node, Type::makeError());
}

void SemanticAnalyzer::visit(AssignExpr& node) {
    TypePtr valueType = inferType(node.value.get());

    // Check that the target is assignable
    if (auto* ident = dynamic_cast<IdentifierExpr*>(node.target.get())) {
        auto sym = symbols_.resolve(ident->name);
        if (!sym) {
            nameError("use of undeclared identifier '" + ident->name + "'", ident->location);
            setType(&node, Type::makeError());
            return;
        }
        if (!sym->isMutable) {
            typeError("cannot assign to immutable variable '" + ident->name + "'",
                      node.location);
        }
        if (sym->type && !valueType->isAssignableTo(sym->type)) {
            typeError("cannot assign value of type '" + valueType->toString()
                      + "' to variable of type '" + sym->type->toString() + "'",
                      node.location);
        }
        setType(&node, valueType);
        return;
    }

    // For member access and index targets, just visit them
    if (node.target) {
        node.target->accept(*this);
    }
    setType(&node, valueType);
}

void SemanticAnalyzer::visit(CompoundAssignExpr& node) {
    TypePtr targetType = inferType(node.target.get());
    TypePtr valueType = inferType(node.value.get());

    // Check mutability
    if (auto* ident = dynamic_cast<IdentifierExpr*>(node.target.get())) {
        auto sym = symbols_.resolve(ident->name);
        if (sym && !sym->isMutable) {
            typeError("cannot assign to immutable variable '" + ident->name + "'",
                      node.location);
        }
    }

    // The compound assignment op determines the required types
    // +=, -=, *=, /=, %= require numeric (or string for +=)
    // &=, |=, ^=, <<=, >>= require int
    if (targetType->isError() || valueType->isError()) {
        setType(&node, Type::makeError());
        return;
    }

    switch (node.op) {
        case TokenType::PlusEqual:
            if (targetType->kind == TypeKind::String && valueType->kind == TypeKind::String) {
                setType(&node, Type::makeString());
                return;
            }
            if (targetType->isNumeric() && valueType->isNumeric()) {
                setType(&node, targetType);
                return;
            }
            typeError("operator '+=' requires numeric or string operands", node.location);
            setType(&node, Type::makeError());
            return;

        case TokenType::MinusEqual:
        case TokenType::StarEqual:
        case TokenType::SlashEqual:
        case TokenType::PercentEqual:
            if (targetType->isNumeric() && valueType->isNumeric()) {
                setType(&node, targetType);
                return;
            }
            typeError("operator '" + std::string(tokenTypeToString(node.op))
                      + "' requires numeric operands", node.location);
            setType(&node, Type::makeError());
            return;

        case TokenType::AmpersandEqual:
        case TokenType::PipeEqual:
        case TokenType::CaretEqual:
        case TokenType::ShiftLeftEqual:
        case TokenType::ShiftRightEqual:
            if (targetType->isIntegral() && valueType->isIntegral()) {
                setType(&node, Type::makeInt());
                return;
            }
            typeError("operator '" + std::string(tokenTypeToString(node.op))
                      + "' requires int operands", node.location);
            setType(&node, Type::makeError());
            return;

        default:
            setType(&node, Type::makeError());
            return;
    }
}

void SemanticAnalyzer::visit(ArrayLiteral& node) {
    if (node.elements.empty()) {
        // Empty array — type is [<unknown>], use a type variable
        setType(&node, Type::makeArray(Type::makeTypeVariable(nextTypeVarId_++)));
        return;
    }

    TypePtr elemType = inferType(node.elements[0].get());
    for (size_t i = 1; i < node.elements.size(); ++i) {
        TypePtr t = inferType(node.elements[i].get());
        if (!t->isError() && !elemType->isError() && !t->equals(elemType)) {
            // Allow numeric widening within arrays
            if (elemType->isNumeric() && t->isNumeric()) {
                if (t->kind == TypeKind::Float || elemType->kind == TypeKind::Float) {
                    elemType = Type::makeFloat();
                }
            } else {
                typeError("array element at index " + std::to_string(i)
                          + " has type '" + t->toString()
                          + "', expected '" + elemType->toString() + "'",
                          node.elements[i]->location);
            }
        }
    }

    setType(&node, Type::makeArray(elemType));
}

void SemanticAnalyzer::visit(MapLiteral& node) {
    if (node.entries.empty()) {
        int keyVarId = nextTypeVarId_++;
        int valVarId = nextTypeVarId_++;
        setType(&node, Type::makeMap(
            Type::makeTypeVariable(keyVarId),
            Type::makeTypeVariable(valVarId)));
        return;
    }

    TypePtr keyType = inferType(node.entries[0].first.get());
    TypePtr valType = inferType(node.entries[0].second.get());

    for (size_t i = 1; i < node.entries.size(); ++i) {
        TypePtr kt = inferType(node.entries[i].first.get());
        TypePtr vt = inferType(node.entries[i].second.get());
        if (!kt->isError() && !keyType->isError() && !kt->equals(keyType)) {
            typeError("map key at index " + std::to_string(i)
                      + " has type '" + kt->toString()
                      + "', expected '" + keyType->toString() + "'",
                      node.entries[i].first->location);
        }
        if (!vt->isError() && !valType->isError() && !vt->equals(valType)) {
            typeError("map value at index " + std::to_string(i)
                      + " has type '" + vt->toString()
                      + "', expected '" + valType->toString() + "'",
                      node.entries[i].second->location);
        }
    }

    setType(&node, Type::makeMap(keyType, valType));
}

void SemanticAnalyzer::visit(TupleLiteral& node) {
    std::vector<TypePtr> elemTypes;
    for (auto& elem : node.elements) {
        elemTypes.push_back(inferType(elem.get()));
    }
    setType(&node, Type::makeTuple(std::move(elemTypes)));
}

void SemanticAnalyzer::visit(LambdaExpr& node) {
    symbols_.pushScope(Scope::Kind::Function, "<lambda>");

    std::vector<TypePtr> paramTypes;
    for (auto& param : node.params) {
        TypePtr paramType = param.type
            ? resolveTypeAnnotation(param.type.get())
            : Type::makeTypeVariable(nextTypeVarId_++);
        paramTypes.push_back(paramType);

        Symbol sym(param.name, paramType, false, node.location);
        symbols_.declare(param.name, sym);
    }

    TypePtr declaredRetType = node.returnType
        ? resolveTypeAnnotation(node.returnType.get())
        : nullptr;

    if (declaredRetType) {
        symbols_.setReturnType(declaredRetType);
    }

    TypePtr bodyType = inferType(node.body.get());

    TypePtr retType = declaredRetType ? declaredRetType : bodyType;
    symbols_.popScope();

    setType(&node, Type::makeFunction(std::move(paramTypes), retType));
}

void SemanticAnalyzer::visit(IfExpr& node) {
    TypePtr condType = inferType(node.condition.get());
    if (condType && !condType->isError() && condType->kind != TypeKind::Bool) {
        typeError("if condition must be 'bool', got '" + condType->toString() + "'",
                  node.condition->location);
    }

    TypePtr thenType = inferType(node.thenBranch.get());

    if (node.elseBranch) {
        TypePtr elseType = inferType(node.elseBranch.get());

        // Both branches should have compatible types
        if (thenType->isNever()) {
            setType(&node, elseType);
        } else if (elseType->isNever()) {
            setType(&node, thenType);
        } else if (thenType->equals(elseType)) {
            setType(&node, thenType);
        } else if (thenType->isAssignableTo(elseType)) {
            setType(&node, elseType);
        } else if (elseType->isAssignableTo(thenType)) {
            setType(&node, thenType);
        } else {
            typeError("if/else branches have incompatible types: '"
                      + thenType->toString() + "' and '" + elseType->toString() + "'",
                      node.location);
            setType(&node, Type::makeError());
        }
    } else {
        // No else branch — the if expression has type void
        setType(&node, Type::makeVoid());
    }
}

void SemanticAnalyzer::visit(MatchExpr& node) {
    TypePtr subjectType = inferType(node.subject.get());

    TypePtr resultType = nullptr;

    for (auto& arm : node.arms) {
        symbols_.pushScope(Scope::Kind::Block, "<match-arm>");

        // Bind pattern variables
        if (arm.pattern) {
            currentMatchType_ = subjectType;
            bindPattern(arm.pattern.get(), subjectType);
            currentMatchType_ = nullptr;
        }

        // Check guard
        if (arm.guard) {
            TypePtr guardType = inferType(arm.guard.get());
            if (guardType && !guardType->isError() && guardType->kind != TypeKind::Bool) {
                typeError("match guard must be 'bool', got '" + guardType->toString() + "'",
                          arm.guard->location);
            }
        }

        // Check body
        TypePtr armType = inferType(arm.body.get());

        if (!resultType) {
            resultType = armType;
        } else if (!armType->isError() && !resultType->isError()) {
            if (armType->isNever()) {
                // never doesn't affect the result type
            } else if (resultType->isNever()) {
                resultType = armType;
            } else if (!armType->equals(resultType)) {
                // Allow compatible types
                if (!armType->isAssignableTo(resultType) && !resultType->isAssignableTo(armType)) {
                    typeError("match arms have incompatible types: '"
                              + resultType->toString() + "' and '" + armType->toString() + "'",
                              arm.body->location);
                }
            }
        }

        symbols_.popScope();
    }

    setType(&node, resultType ? resultType : Type::makeVoid());
}

void SemanticAnalyzer::visit(BlockExpr& node) {
    symbols_.pushScope(Scope::Kind::Block, "<block>");

    for (auto& stmt : node.statements) {
        stmt->accept(*this);
    }

    TypePtr resultType;
    if (node.finalExpr) {
        resultType = inferType(node.finalExpr.get());
    } else {
        resultType = Type::makeVoid();
    }

    symbols_.popScope();
    setType(&node, resultType);
}

void SemanticAnalyzer::visit(RangeExpr& node) {
    TypePtr startType = inferType(node.start.get());
    TypePtr endType = inferType(node.end.get());

    if (!startType->isError() && !startType->isIntegral()) {
        typeError("range start must be 'int', got '" + startType->toString() + "'",
                  node.start->location);
    }
    if (!endType->isError() && !endType->isIntegral()) {
        typeError("range end must be 'int', got '" + endType->toString() + "'",
                  node.end->location);
    }

    // A range is represented as Array<int> for iteration purposes
    setType(&node, Type::makeArray(Type::makeInt()));
}

void SemanticAnalyzer::visit(SpreadExpr& node) {
    TypePtr exprType = inferType(node.expr.get());

    if (exprType->kind == TypeKind::Array) {
        setType(&node, exprType);
    } else {
        typeError("spread operator requires an array, got '" + exprType->toString() + "'",
                  node.location);
        setType(&node, Type::makeError());
    }
}

void SemanticAnalyzer::visit(TryExpr& node) {
    TypePtr bodyType = inferType(node.tryBody.get());

    TypePtr resultType = bodyType;

    for (auto& catchClause : node.catches) {
        symbols_.pushScope(Scope::Kind::Block, "<catch>");

        if (catchClause.pattern) {
            bindPattern(catchClause.pattern.get(), Type::makeError());
        }

        TypePtr catchType = inferType(catchClause.body.get());

        if (resultType && catchType && !resultType->isError() && !catchType->isError()) {
            if (!catchType->equals(resultType) && !catchType->isNever()) {
                // Catch body type should be compatible with try body type
                if (!catchType->isAssignableTo(resultType)) {
                    // Widen to the catch type if possible
                    if (resultType->isAssignableTo(catchType)) {
                        resultType = catchType;
                    }
                }
            }
        }

        symbols_.popScope();
    }

    setType(&node, resultType ? resultType : Type::makeError());
}

void SemanticAnalyzer::visit(PipeExpr& node) {
    TypePtr leftType = inferType(node.left.get());

    // The right side should be a callable that accepts the left type as first argument
    TypePtr rightType = inferType(node.right.get());

    if (rightType->isCallable() && rightType->returnType) {
        setType(&node, rightType->returnType);
    } else {
        // Can't determine the result type of the pipe
        setType(&node, Type::makeError());
    }
}

void SemanticAnalyzer::visit(StructLiteral& node) {
    auto sym = symbols_.resolve(node.name);
    if (!sym || !sym->isType) {
        nameError("unknown struct type '" + node.name + "'", node.location);
        // Still visit field expressions
        for (auto& [fieldName, fieldExpr] : node.fields) {
            if (fieldExpr) fieldExpr->accept(*this);
        }
        setType(&node, Type::makeError());
        return;
    }

    TypePtr structType = sym->type;
    if (structType->kind != TypeKind::Struct) {
        typeError("'" + node.name + "' is not a struct type", node.location);
        for (auto& [fieldName, fieldExpr] : node.fields) {
            if (fieldExpr) fieldExpr->accept(*this);
        }
        setType(&node, Type::makeError());
        return;
    }

    // Check each field
    for (auto& [fieldName, fieldExpr] : node.fields) {
        TypePtr fieldValType = inferType(fieldExpr.get());

        auto it = structType->fields.find(fieldName);
        if (it == structType->fields.end()) {
            typeError("struct '" + node.name + "' has no field '" + fieldName + "'",
                      fieldExpr->location);
        } else {
            if (!fieldValType->isAssignableTo(it->second)) {
                typeError("field '" + fieldName + "' expects type '"
                          + it->second->toString() + "', got '"
                          + fieldValType->toString() + "'",
                          fieldExpr->location);
            }
        }
    }

    setType(&node, structType);
}

void SemanticAnalyzer::visit(CastExpr& node) {
    TypePtr exprType = inferType(node.expr.get());
    TypePtr targetType = resolveTypeAnnotation(node.targetType.get());

    // Basic cast validation — allow numeric casts and identity casts
    if (!exprType->isError() && !targetType->isError()) {
        bool validCast = exprType->equals(targetType) ||
                         (exprType->isNumeric() && targetType->isNumeric()) ||
                         (exprType->kind == TypeKind::Char && targetType->isIntegral()) ||
                         (exprType->isIntegral() && targetType->kind == TypeKind::Char);
        if (!validCast) {
            typeError("cannot cast '" + exprType->toString() + "' to '"
                      + targetType->toString() + "'", node.location);
        }
    }

    setType(&node, targetType);
}

// ═══════════════════════════════════════════════════════════════════════════
// VISITOR IMPLEMENTATIONS — Statements
// ═══════════════════════════════════════════════════════════════════════════

void SemanticAnalyzer::visit(ExpressionStmt& node) {
    if (node.expression) {
        node.expression->accept(*this);
    }
}

void SemanticAnalyzer::visit(LetStmt& node) {
    // Resolve the declared type annotation (if any)
    TypePtr declaredType = node.type
        ? resolveTypeAnnotation(node.type.get())
        : nullptr;

    // Infer the type from the initializer (if any)
    TypePtr initType = node.initializer
        ? inferType(node.initializer.get())
        : nullptr;

    // Determine the final type
    TypePtr finalType;
    if (declaredType && initType) {
        // Both declared and inferred — check compatibility
        if (!initType->isAssignableTo(declaredType)) {
            typeError("cannot initialize variable of type '" + declaredType->toString()
                      + "' with value of type '" + initType->toString() + "'",
                      node.location);
        }
        finalType = declaredType;
    } else if (declaredType) {
        finalType = declaredType;
    } else if (initType) {
        finalType = initType;
    } else {
        typeError("variable declaration requires either a type annotation or an initializer",
                  node.location);
        finalType = Type::makeError();
    }

    // Bind the pattern
    if (node.pattern) {
        bindPattern(node.pattern.get(), finalType, node.isMutable);
    }
}

void SemanticAnalyzer::visit(ReturnStmt& node) {
    if (!symbols_.isInsideFunction()) {
        error("'return' outside of function", node.location);
        return;
    }

    TypePtr retType = symbols_.getReturnType();

    if (node.value) {
        TypePtr valueType = inferType(node.value.get());
        if (retType && !valueType->isAssignableTo(retType)) {
            typeError("return value has type '" + valueType->toString()
                      + "', expected '" + retType->toString() + "'",
                      node.location);
        }
    } else {
        // Bare return — function should return void
        if (retType && !retType->isVoid() && !retType->isError()) {
            typeError("non-void function should return a value", node.location);
        }
    }
}

void SemanticAnalyzer::visit(BreakStmt& node) {
    if (!symbols_.isInsideLoop()) {
        error("'break' outside of loop", node.location);
    }
    if (node.value) {
        node.value->accept(*this);
    }
}

void SemanticAnalyzer::visit(ContinueStmt& node) {
    if (!symbols_.isInsideLoop()) {
        error("'continue' outside of loop", node.location);
    }
}

void SemanticAnalyzer::visit(WhileStmt& node) {
    TypePtr condType = inferType(node.condition.get());
    if (condType && !condType->isError() && condType->kind != TypeKind::Bool) {
        typeError("while condition must be 'bool', got '" + condType->toString() + "'",
                  node.condition->location);
    }

    symbols_.pushScope(Scope::Kind::Loop, "<while>");
    if (node.body) {
        node.body->accept(*this);
    }
    symbols_.popScope();
}

void SemanticAnalyzer::visit(ForStmt& node) {
    TypePtr iterableType = inferType(node.iterable.get());

    // Determine the element type from the iterable
    TypePtr elemType;
    if (iterableType->kind == TypeKind::Array && iterableType->elementType) {
        elemType = iterableType->elementType;
    } else if (iterableType->kind == TypeKind::String) {
        elemType = Type::makeChar();
    } else if (iterableType->kind == TypeKind::Map && iterableType->typeArgs.size() >= 2) {
        // Iterating over a map yields (key, value) tuples
        elemType = Type::makeTuple({iterableType->typeArgs[0], iterableType->typeArgs[1]});
    } else if (iterableType->isError()) {
        elemType = Type::makeError();
    } else {
        typeError("type '" + iterableType->toString() + "' is not iterable",
                  node.iterable->location);
        elemType = Type::makeError();
    }

    symbols_.pushScope(Scope::Kind::Loop, "<for>");

    // Bind the pattern with the element type
    if (node.pattern) {
        bindPattern(node.pattern.get(), elemType);
    }

    if (node.body) {
        node.body->accept(*this);
    }

    symbols_.popScope();
}

void SemanticAnalyzer::visit(LoopStmt& node) {
    symbols_.pushScope(Scope::Kind::Loop, node.label.empty() ? "<loop>" : node.label);
    if (node.body) {
        node.body->accept(*this);
    }
    symbols_.popScope();
}

void SemanticAnalyzer::visit(ThrowStmt& node) {
    if (node.value) {
        node.value->accept(*this);
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// VISITOR IMPLEMENTATIONS — Declarations
// ═══════════════════════════════════════════════════════════════════════════

void SemanticAnalyzer::visit(FunctionDecl& node) {
    // The function was already pre-registered in the first pass.
    // Now we need to analyze the body.

    symbols_.pushScope(Scope::Kind::Function, node.name);

    // Register generic parameters
    for (auto& gp : node.genericParams) {
        std::vector<TypePtr> bounds;
        for (auto& bound : gp.bounds) {
            bounds.push_back(resolveTypeAnnotation(bound.get()));
        }
        auto genericType = Type::makeGeneric(gp.name, std::move(bounds));
        Symbol sym(gp.name, genericType, false, node.location);
        sym.isType = true;
        symbols_.declare(gp.name, sym);
    }

    // Register parameters
    std::vector<TypePtr> paramTypes;
    for (auto& param : node.params) {
        TypePtr paramType = param.type
            ? resolveTypeAnnotation(param.type.get())
            : Type::makeError();
        paramTypes.push_back(paramType);

        Symbol sym(param.name, paramType, param.isMutable, node.location);
        symbols_.declare(param.name, sym);

        // Check default value type
        if (param.defaultValue) {
            TypePtr defaultType = inferType(param.defaultValue.get());
            if (!defaultType->isAssignableTo(paramType)) {
                typeError("default value for parameter '" + param.name
                          + "' has type '" + defaultType->toString()
                          + "', expected '" + paramType->toString() + "'",
                          param.defaultValue->location);
            }
        }
    }

    // Set return type
    TypePtr retType = node.returnType
        ? resolveTypeAnnotation(node.returnType.get())
        : Type::makeVoid();
    symbols_.setReturnType(retType);

    // Analyze body
    if (node.body) {
        TypePtr bodyType = inferType(node.body.get());

        // Check that the body type matches the declared return type
        if (!retType->isVoid() && !retType->isError() && !bodyType->isError()) {
            if (!bodyType->isAssignableTo(retType) && !bodyType->isNever()) {
                typeError("function '" + node.name + "' should return '"
                          + retType->toString() + "', but body has type '"
                          + bodyType->toString() + "'",
                          node.location);
            }
        }
    }

    symbols_.popScope();
}

void SemanticAnalyzer::visit(StructDecl& node) {
    // The struct was pre-registered. Now resolve field types and update.
    auto sym = symbols_.resolve(node.name);
    if (!sym) return;  // Shouldn't happen

    TypePtr structType = sym->type;

    symbols_.pushScope(Scope::Kind::Struct, node.name);

    // Register generic parameters
    for (auto& gp : node.genericParams) {
        std::vector<TypePtr> bounds;
        for (auto& bound : gp.bounds) {
            bounds.push_back(resolveTypeAnnotation(bound.get()));
        }
        auto genericType = Type::makeGeneric(gp.name, std::move(bounds));
        Symbol gsym(gp.name, genericType, false, node.location);
        gsym.isType = true;
        symbols_.declare(gp.name, gsym);
    }

    // Resolve field types
    std::unordered_map<std::string, TypePtr> fields;
    for (auto& field : node.fields) {
        TypePtr fieldType = resolveTypeAnnotation(field.type.get());
        fields[field.name] = fieldType;
    }

    // Update the struct type with resolved fields
    structType->fields = std::move(fields);

    symbols_.popScope();
}

void SemanticAnalyzer::visit(EnumDecl& node) {
    auto sym = symbols_.resolve(node.name);
    if (!sym) return;

    TypePtr enumType = sym->type;

    symbols_.pushScope(Scope::Kind::Enum, node.name);

    // Register generic parameters
    for (auto& gp : node.genericParams) {
        std::vector<TypePtr> bounds;
        for (auto& bound : gp.bounds) {
            bounds.push_back(resolveTypeAnnotation(bound.get()));
        }
        auto genericType = Type::makeGeneric(gp.name, std::move(bounds));
        Symbol gsym(gp.name, genericType, false, node.location);
        gsym.isType = true;
        symbols_.declare(gp.name, gsym);
    }

    // Resolve variants
    for (auto& variant : node.variants) {
        Type::EnumVariantInfo info;
        info.name = variant.name;

        for (auto& tupleField : variant.tupleFields) {
            info.tupleTypes.push_back(resolveTypeAnnotation(tupleField.get()));
        }

        for (auto& structField : variant.structFields) {
            info.structFields[structField.name] = resolveTypeAnnotation(structField.type.get());
        }

        enumType->variants.push_back(std::move(info));
    }

    symbols_.popScope();
}

void SemanticAnalyzer::visit(TraitDecl& node) {
    auto sym = symbols_.resolve(node.name);
    if (!sym) return;

    TypePtr traitType = sym->type;

    symbols_.pushScope(Scope::Kind::Trait, node.name);

    // Register generic parameters
    for (auto& gp : node.genericParams) {
        std::vector<TypePtr> bounds;
        for (auto& bound : gp.bounds) {
            bounds.push_back(resolveTypeAnnotation(bound.get()));
        }
        auto genericType = Type::makeGeneric(gp.name, std::move(bounds));
        Symbol gsym(gp.name, genericType, false, node.location);
        gsym.isType = true;
        symbols_.declare(gp.name, gsym);
    }

    // Register Self type
    Symbol selfSym("Self", traitType, false, node.location);
    selfSym.isType = true;
    symbols_.declare("Self", selfSym);

    // Process method signatures
    for (auto& method : node.methods) {
        Type::MethodSignature sig;
        sig.name = method->name;

        for (auto& param : method->params) {
            if (param.type) {
                sig.paramTypes.push_back(resolveTypeAnnotation(param.type.get()));
            } else {
                sig.paramTypes.push_back(Type::makeError());
            }
        }

        sig.returnType = method->returnType
            ? resolveTypeAnnotation(method->returnType.get())
            : Type::makeVoid();

        traitType->methods.push_back(std::move(sig));

        // Analyze method body if present
        if (method->body) {
            method->accept(*this);
        }
    }

    symbols_.popScope();
}

void SemanticAnalyzer::visit(ImplDecl& node) {
    TypePtr targetType = resolveTypeAnnotation(node.targetType.get());

    if (node.traitType) {
        TypePtr traitType = resolveTypeAnnotation(node.traitType.get());
        // Validate that the trait exists
        if (traitType->isError()) {
            typeError("unknown trait in impl declaration", node.location);
        }
    }

    symbols_.pushScope(Scope::Kind::Impl, "<impl>");

    // Register generic parameters
    for (auto& gp : node.genericParams) {
        std::vector<TypePtr> bounds;
        for (auto& bound : gp.bounds) {
            bounds.push_back(resolveTypeAnnotation(bound.get()));
        }
        auto genericType = Type::makeGeneric(gp.name, std::move(bounds));
        Symbol gsym(gp.name, genericType, false, node.location);
        gsym.isType = true;
        symbols_.declare(gp.name, gsym);
    }

    // Register Self as the target type
    Symbol selfSym("Self", targetType, false, node.location);
    selfSym.isType = true;
    symbols_.declare("Self", selfSym);

    // Register 'self' as a value of the target type
    Symbol selfValSym("self", targetType, false, node.location);
    symbols_.declare("self", selfValSym);

    // Analyze each method
    for (auto& method : node.methods) {
        // Register the method on the target type
        if (targetType && !targetType->isError()) {
            Type::MethodSignature sig;
            sig.name = method->name;
            for (auto& param : method->params) {
                if (param.type) {
                    sig.paramTypes.push_back(resolveTypeAnnotation(param.type.get()));
                } else {
                    sig.paramTypes.push_back(Type::makeError());
                }
            }
            sig.returnType = method->returnType
                ? resolveTypeAnnotation(method->returnType.get())
                : Type::makeVoid();
            targetType->methods.push_back(std::move(sig));
        }

        method->accept(*this);
    }

    symbols_.popScope();
}

void SemanticAnalyzer::visit(TypeAliasDecl& node) {
    TypePtr aliasedType = resolveTypeAnnotation(node.type.get());

    Symbol sym(node.name, aliasedType, false, node.location);
    sym.isType = true;
    // May already be declared if there's a conflict
    if (!symbols_.declare(node.name, sym)) {
        nameError("redeclaration of type '" + node.name + "'", node.location);
    }
}

void SemanticAnalyzer::visit(ModuleDecl& node) {
    auto modType = Type::makeStruct(node.name, {});  // Module represented as a namespace
    Symbol sym(node.name, modType, false, node.location);
    sym.isModule = true;
    symbols_.declare(node.name, sym);

    symbols_.pushScope(Scope::Kind::Module, node.name);

    for (auto& stmt : node.body) {
        stmt->accept(*this);
    }

    symbols_.popScope();
}

void SemanticAnalyzer::visit(UseDecl& node) {
    // Use declarations import names from modules.
    // For now, we just validate that the path is non-empty.
    if (node.path.empty()) {
        error("empty use path", node.location);
        return;
    }

    // If there's an alias, register it as a symbol
    if (!node.alias.empty()) {
        Symbol sym(node.alias, Type::makeError(), false, node.location);
        sym.isModule = true;
        symbols_.declare(node.alias, sym);
    }
    // For glob imports (use module::*), we'd need module resolution infrastructure
}

void SemanticAnalyzer::visit(ConstDecl& node) {
    TypePtr declaredType = node.type
        ? resolveTypeAnnotation(node.type.get())
        : nullptr;

    TypePtr valueType = node.value
        ? inferType(node.value.get())
        : nullptr;

    TypePtr finalType;
    if (declaredType && valueType) {
        if (!valueType->isAssignableTo(declaredType)) {
            typeError("constant '" + node.name + "' declared as '"
                      + declaredType->toString() + "' but initialized with '"
                      + valueType->toString() + "'",
                      node.location);
        }
        finalType = declaredType;
    } else if (declaredType) {
        finalType = declaredType;
    } else if (valueType) {
        finalType = valueType;
    } else {
        typeError("constant declaration requires a type or initializer", node.location);
        finalType = Type::makeError();
    }

    Symbol sym(node.name, finalType, false, node.location);  // Constants are never mutable
    if (!symbols_.declare(node.name, sym)) {
        nameError("redeclaration of '" + node.name + "'", node.location);
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// VISITOR IMPLEMENTATIONS — Patterns
// ═══════════════════════════════════════════════════════════════════════════

void SemanticAnalyzer::visit(LiteralPattern& node) {
    if (node.literal) {
        node.literal->accept(*this);
        setType(&node, getType(node.literal.get()));
    } else {
        setType(&node, Type::makeError());
    }
}

void SemanticAnalyzer::visit(IdentifierPattern& node) {
    // The type is set by bindPattern when used in a let/match context
    // If visited standalone, set to error
    if (!getType(&node) || getType(&node)->isError()) {
        setType(&node, Type::makeError());
    }
}

void SemanticAnalyzer::visit(WildcardPattern& node) {
    setType(&node, Type::makeVoid());
}

void SemanticAnalyzer::visit(TuplePattern& node) {
    std::vector<TypePtr> elemTypes;
    for (auto& elem : node.elements) {
        elem->accept(*this);
        elemTypes.push_back(getType(elem.get()));
    }
    setType(&node, Type::makeTuple(std::move(elemTypes)));
}

void SemanticAnalyzer::visit(StructPattern& node) {
    auto sym = symbols_.resolve(node.structName);
    if (!sym || !sym->isType) {
        nameError("unknown struct type '" + node.structName + "' in pattern", node.location);
        setType(&node, Type::makeError());
        return;
    }
    setType(&node, sym->type);

    for (auto& [fieldName, fieldPat] : node.fields) {
        if (fieldPat) fieldPat->accept(*this);
    }
}

void SemanticAnalyzer::visit(EnumPattern& node) {
    auto sym = symbols_.resolve(node.enumName);
    if (!sym || !sym->isType) {
        nameError("unknown enum type '" + node.enumName + "' in pattern", node.location);
        setType(&node, Type::makeError());
        return;
    }

    // Validate variant exists
    TypePtr enumType = sym->type;
    if (enumType->kind == TypeKind::Enum) {
        bool found = false;
        for (auto& variant : enumType->variants) {
            if (variant.name == node.variantName) {
                found = true;
                break;
            }
        }
        if (!found) {
            nameError("enum '" + node.enumName + "' has no variant '" + node.variantName + "'",
                      node.location);
        }
    }

    setType(&node, enumType);

    for (auto& field : node.fields) {
        if (field) field->accept(*this);
    }
}

void SemanticAnalyzer::visit(OrPattern& node) {
    TypePtr resultType = nullptr;
    for (auto& alt : node.alternatives) {
        alt->accept(*this);
        TypePtr altType = getType(alt.get());
        if (!resultType) {
            resultType = altType;
        }
    }
    setType(&node, resultType ? resultType : Type::makeError());
}

void SemanticAnalyzer::visit(RangePattern& node) {
    if (node.start) node.start->accept(*this);
    if (node.end) node.end->accept(*this);

    TypePtr startType = node.start ? getType(node.start.get()) : Type::makeInt();
    setType(&node, startType);
}

// ═══════════════════════════════════════════════════════════════════════════
// VISITOR IMPLEMENTATIONS — Type Annotations
// ═══════════════════════════════════════════════════════════════════════════

void SemanticAnalyzer::visit(SimpleType& node) {
    // Map built-in type names to semantic types
    if (node.name == "int") {
        setType(&node, Type::makeInt());
    } else if (node.name == "float") {
        setType(&node, Type::makeFloat());
    } else if (node.name == "bool") {
        setType(&node, Type::makeBool());
    } else if (node.name == "string") {
        setType(&node, Type::makeString());
    } else if (node.name == "char") {
        setType(&node, Type::makeChar());
    } else if (node.name == "void") {
        setType(&node, Type::makeVoid());
    } else if (node.name == "never") {
        setType(&node, Type::makeNever());
    } else if (node.name == "Self") {
        // Look up Self in the current scope (set in trait/impl contexts)
        auto sym = symbols_.resolve("Self");
        if (sym && sym->isType) {
            setType(&node, sym->type);
        } else {
            typeError("'Self' can only be used inside a trait or impl block", node.location);
            setType(&node, Type::makeError());
        }
    } else {
        // Look up user-defined type
        auto sym = symbols_.resolve(node.name);
        if (sym && sym->isType) {
            setType(&node, sym->type);
        } else {
            typeError("unknown type '" + node.name + "'", node.location);
            setType(&node, Type::makeError());
        }
    }
}

void SemanticAnalyzer::visit(ArrayType& node) {
    TypePtr elemType = resolveTypeAnnotation(node.elementType.get());
    setType(&node, Type::makeArray(elemType));
}

void SemanticAnalyzer::visit(TupleType& node) {
    std::vector<TypePtr> elemTypes;
    for (auto& elem : node.elementTypes) {
        elemTypes.push_back(resolveTypeAnnotation(elem.get()));
    }
    setType(&node, Type::makeTuple(std::move(elemTypes)));
}

void SemanticAnalyzer::visit(FunctionType& node) {
    std::vector<TypePtr> paramTypes;
    for (auto& param : node.paramTypes) {
        paramTypes.push_back(resolveTypeAnnotation(param.get()));
    }
    TypePtr retType = resolveTypeAnnotation(node.returnType.get());
    setType(&node, Type::makeFunction(std::move(paramTypes), retType));
}

void SemanticAnalyzer::visit(OptionalType& node) {
    TypePtr innerType = resolveTypeAnnotation(node.innerType.get());
    setType(&node, Type::makeOptional(innerType));
}

void SemanticAnalyzer::visit(GenericType& node) {
    // Look up the base type
    auto sym = symbols_.resolve(node.name);
    if (!sym || !sym->isType) {
        typeError("unknown type '" + node.name + "'", node.location);
        setType(&node, Type::makeError());
        return;
    }

    // Resolve type arguments
    std::vector<TypePtr> resolvedArgs;
    for (auto& arg : node.typeArgs) {
        resolvedArgs.push_back(resolveTypeAnnotation(arg.get()));
    }

    // For now, return the base type with type args stored
    // Full generic instantiation would require more infrastructure
    TypePtr baseType = sym->type;
    if (baseType) {
        // Create a copy-like type with the type args
        auto result = std::make_shared<Type>(baseType->kind, baseType->name);
        result->fields = baseType->fields;
        result->variants = baseType->variants;
        result->methods = baseType->methods;
        result->typeArgs = std::move(resolvedArgs);
        setType(&node, result);
    } else {
        setType(&node, Type::makeError());
    }
}

void SemanticAnalyzer::visit(ParForStmt& node) {
    TypePtr iterType = inferType(node.iterable.get());
    
    symbols_.enterScope();
    // In a real compiler, we infer the yield type of iterType
    bindPattern(node.pattern.get(), Type::makeError(), false);
    if (node.body) {
        node.body->accept(*this);
    }
    symbols_.exitScope();
}

void SemanticAnalyzer::checkBorrow(const std::string& name, const SourceLocation& loc) {
    if (movedVariables_[name]) {
        error("Use of moved value '" + name + "' (Affine Type/Borrow Checker Violation)", loc);
    }
}

} // namespace nyx
