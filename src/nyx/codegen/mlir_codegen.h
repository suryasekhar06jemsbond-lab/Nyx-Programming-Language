#pragma once

#include "../ast/ast.h"
#include <mlir/IR/Builders.h>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/MLIRContext.h>
#include <mlir/Dialect/LLVMIR/LLVMDialect.h>
#include <mlir/Dialect/Linalg/IR/Linalg.h>
#include <mlir/Dialect/Arith/IR/Arith.h>
#include <mlir/Dialect/Func/IR/FuncOps.h>
#include <mlir/Dialect/MemRef/IR/MemRef.h>
#include <mlir/Dialect/SCF/IR/SCF.h>
#include <unordered_map>
#include <memory>
#include <string>

namespace nyx {

class MLIRGen : public ASTVisitor {
public:
    MLIRGen(mlir::MLIRContext& context);
    
    mlir::ModuleOp generate(Program& program);

    // Expressions
    void visit(NumberLiteral& node) override;
    void visit(FloatLiteral& node) override;
    void visit(BoolLiteral& node) override;
    void visit(StringLiteral& node) override;
    void visit(CharLiteral& node) override;
    void visit(NilLiteral& node) override;
    void visit(IdentifierExpr& node) override;
    void visit(BinaryExpr& node) override;
    void visit(UnaryExpr& node) override;
    void visit(CallExpr& node) override;
    void visit(IndexExpr& node) override;
    void visit(MemberAccessExpr& node) override;
    void visit(MethodCallExpr& node) override;
    void visit(AssignExpr& node) override;
    void visit(CompoundAssignExpr& node) override;
    void visit(ArrayLiteral& node) override;
    void visit(MapLiteral& node) override;
    void visit(TupleLiteral& node) override;
    void visit(LambdaExpr& node) override;
    void visit(IfExpr& node) override;
    void visit(MatchExpr& node) override;
    void visit(BlockExpr& node) override;
    void visit(RangeExpr& node) override;
    void visit(SpreadExpr& node) override;
    void visit(TryExpr& node) override;
    void visit(PipeExpr& node) override;
    void visit(StructLiteral& node) override;
    void visit(CastExpr& node) override;

    // Statements
    void visit(ExpressionStmt& node) override;
    void visit(LetStmt& node) override;
    void visit(ReturnStmt& node) override;
    void visit(BreakStmt& node) override;
    void visit(ContinueStmt& node) override;
    void visit(WhileStmt& node) override;
    void visit(ForStmt& node) override;
    void visit(ParForStmt& node) override;
    void visit(LoopStmt& node) override;
    void visit(ThrowStmt& node) override;

    // Declarations
    void visit(FunctionDecl& node) override;
    void visit(StructDecl& node) override;
    void visit(EnumDecl& node) override;
    void visit(TraitDecl& node) override;
    void visit(ImplDecl& node) override;
    void visit(TypeAliasDecl& node) override;
    void visit(ModuleDecl& node) override;
    void visit(UseDecl& node) override;
    void visit(ConstDecl& node) override;

    // Patterns
    void visit(LiteralPattern& node) override;
    void visit(IdentifierPattern& node) override;
    void visit(WildcardPattern& node) override;
    void visit(TuplePattern& node) override;
    void visit(StructPattern& node) override;
    void visit(EnumPattern& node) override;
    void visit(OrPattern& node) override;
    void visit(RangePattern& node) override;

    // Type annotations
    void visit(SimpleType& node) override;
    void visit(ArrayType& node) override;
    void visit(TupleType& node) override;
    void visit(FunctionType& node) override;
    void visit(OptionalType& node) override;
    void visit(GenericType& node) override;

private:
    mlir::Location loc(const SourceLocation& location);

    mlir::MLIRContext& context_;
    mlir::OpBuilder builder_;
    mlir::ModuleOp theModule_;
    
    // To support tracking results from visited nodes
    mlir::Value lastValue_;
    
    std::unordered_map<std::string, mlir::Value> symbolTable_;
};

} // namespace nyx
