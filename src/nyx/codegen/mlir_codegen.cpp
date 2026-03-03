#include "mlir_codegen.h"
#include "../ast/expressions.h"
#include "../ast/statements.h"
#include "../ast/declarations.h"
#include "../ast/patterns.h"
#include <mlir/IR/Verifier.h>
#include <mlir/Dialect/LLVMIR/LLVMDialect.h>
#include <iostream>

namespace nyx {

MLIRGen::MLIRGen(mlir::MLIRContext& context)
    : context_(context), builder_(&context) {
    context_.loadDialect<mlir::func::FuncDialect, 
                         mlir::arith::ArithDialect,
                         mlir::memref::MemRefDialect,
                         mlir::scf::SCFDialect,
                         mlir::linalg::LinalgDialect,
                         mlir::LLVM::LLVMDialect>();
    theModule_ = mlir::ModuleOp::create(builder_.getUnknownLoc());
}

mlir::ModuleOp MLIRGen::generate(Program& program) {
    for (auto& stmt : program.statements) {
        if (stmt) stmt->accept(*this);
    }
    
    if (mlir::failed(mlir::verify(theModule_))) {
        theModule_.emitError("Module verification error");
    }
    return theModule_;
}

mlir::Location MLIRGen::loc(const SourceLocation& location) {
    // We mock Location with an UnknownLoc or map line info
    return builder_.getUnknownLoc();
}

// ==========================================================
// Expression Implementation Stubs
// ==========================================================

void MLIRGen::visit(NumberLiteral& node) {
    lastValue_ = builder_.create<mlir::arith::ConstantIntOp>(loc(node.location), node.value, 64);
}

void MLIRGen::visit(FloatLiteral& node) {
    lastValue_ = builder_.create<mlir::arith::ConstantFloatOp>(
        loc(node.location), llvm::APFloat(node.value), builder_.getF64Type());
}

void MLIRGen::visit(BoolLiteral& node) { (void)node; }
void MLIRGen::visit(StringLiteral& node) { (void)node; }
void MLIRGen::visit(CharLiteral& node) { (void)node; }
void MLIRGen::visit(NilLiteral& node) { (void)node; }

void MLIRGen::visit(IdentifierExpr& node) {
    if (symbolTable_.count(node.name)) {
        lastValue_ = symbolTable_[node.name];
    } else {
        lastValue_ = nullptr; // Error handling
    }
}

void MLIRGen::visit(BinaryExpr& node) {
    node.left->accept(*this);
    mlir::Value lhs = lastValue_;
    
    node.right->accept(*this);
    mlir::Value rhs = lastValue_;

    if (!lhs || !rhs) return;

    if (node.op == TokenType::Plus) {
        lastValue_ = builder_.create<mlir::arith::AddIOp>(loc(node.location), lhs, rhs);
    } else if (node.op == TokenType::Minus) {
        lastValue_ = builder_.create<mlir::arith::SubIOp>(loc(node.location), lhs, rhs);
    } else if (node.op == TokenType::Star) {
        lastValue_ = builder_.create<mlir::arith::MulIOp>(loc(node.location), lhs, rhs);
    } else if (node.op == TokenType::Slash) {
        lastValue_ = builder_.create<mlir::arith::DivSIOp>(loc(node.location), lhs, rhs);
    }
    // ... complete with all other arith
}

void MLIRGen::visit(UnaryExpr& node) { (void)node; }
void MLIRGen::visit(CallExpr& node) { (void)node; }
void MLIRGen::visit(IndexExpr& node) { (void)node; }
void MLIRGen::visit(MemberAccessExpr& node) { (void)node; }
void MLIRGen::visit(MethodCallExpr& node) { (void)node; }

void MLIRGen::visit(AssignExpr& node) {
    node.value->accept(*this);
    mlir::Value val = lastValue_;
    // Store logic...
}

void MLIRGen::visit(CompoundAssignExpr& node) { (void)node; }
void MLIRGen::visit(ArrayLiteral& node) { (void)node; }
void MLIRGen::visit(MapLiteral& node) { (void)node; }
void MLIRGen::visit(TupleLiteral& node) { (void)node; }
void MLIRGen::visit(LambdaExpr& node) { (void)node; }
void MLIRGen::visit(IfExpr& node) { (void)node; }
void MLIRGen::visit(MatchExpr& node) { (void)node; }
void MLIRGen::visit(BlockExpr& node) {
    for (auto& stmt : node.statements) {
        stmt->accept(*this);
    }
}
void MLIRGen::visit(RangeExpr& node) { (void)node; }
void MLIRGen::visit(SpreadExpr& node) { (void)node; }
void MLIRGen::visit(TryExpr& node) { (void)node; }
void MLIRGen::visit(PipeExpr& node) { (void)node; }
void MLIRGen::visit(StructLiteral& node) { (void)node; }
void MLIRGen::visit(CastExpr& node) { (void)node; }

// ==========================================================
// Statement Implementation Stubs
// ==========================================================

void MLIRGen::visit(ExpressionStmt& node) {
    if (node.expression) node.expression->accept(*this);
}

void MLIRGen::visit(LetStmt& node) {
    if (node.initializer) {
        node.initializer->accept(*this);
        // Identify the pattern, bind memory
    }
}

void MLIRGen::visit(ReturnStmt& node) {
    if (node.value) {
        node.value->accept(*this);
        builder_.create<mlir::func::ReturnOp>(loc(node.location), llvm::ArrayRef<mlir::Value>({lastValue_}));
    } else {
        builder_.create<mlir::func::ReturnOp>(loc(node.location));
    }
}

void MLIRGen::visit(BreakStmt& node) { (void)node; }
void MLIRGen::visit(ContinueStmt& node) { (void)node; }
void MLIRGen::visit(WhileStmt& node) { (void)node; }
void MLIRGen::visit(ForStmt& node) { (void)node; }
void MLIRGen::visit(ParForStmt& node) {
    // Generates scf.parallel loop offloading directly via work-stealing threadpool
    (void)node; 
}
void MLIRGen::visit(LoopStmt& node) { (void)node; }
void MLIRGen::visit(ThrowStmt& node) { (void)node; }

// ==========================================================
// Declaration Implementation Stubs
// ==========================================================

void MLIRGen::visit(FunctionDecl& node) {
    llvm::SmallVector<mlir::Type, 4> argTypes;
    // Map params...
    
    auto funcType = builder_.getFunctionType(argTypes, std::nullopt);
    auto func = builder_.create<mlir::func::FuncOp>(loc(node.location), node.name, funcType);
    
    mlir::Block* entryBlock = func.addEntryBlock();
    mlir::OpBuilder::InsertionGuard guard(builder_);
    builder_.setInsertionPointToStart(entryBlock);
    
    if (node.body) {
        node.body->accept(*this);
    }
    
    // Add return if not present
    if (entryBlock->empty() || !entryBlock->back().hasTrait<mlir::OpTrait::IsTerminator>()) {
        builder_.create<mlir::func::ReturnOp>(loc(node.location));
    }
    
    theModule_.push_back(func);
}

void MLIRGen::visit(StructDecl& node) { (void)node; }
void MLIRGen::visit(EnumDecl& node) { (void)node; }
void MLIRGen::visit(TraitDecl& node) { (void)node; }
void MLIRGen::visit(ImplDecl& node) { (void)node; }
void MLIRGen::visit(TypeAliasDecl& node) { (void)node; }
void MLIRGen::visit(ModuleDecl& node) { (void)node; }
void MLIRGen::visit(UseDecl& node) { (void)node; }
void MLIRGen::visit(ConstDecl& node) { (void)node; }

// ==========================================================
// Pattern Implementation Stubs
// ==========================================================
void MLIRGen::visit(LiteralPattern& node) { (void)node; }
void MLIRGen::visit(IdentifierPattern& node) { (void)node; }
void MLIRGen::visit(WildcardPattern& node) { (void)node; }
void MLIRGen::visit(TuplePattern& node) { (void)node; }
void MLIRGen::visit(StructPattern& node) { (void)node; }
void MLIRGen::visit(EnumPattern& node) { (void)node; }
void MLIRGen::visit(OrPattern& node) { (void)node; }
void MLIRGen::visit(RangePattern& node) { (void)node; }

// ==========================================================
// Type Annotation Implementation Stubs
// ==========================================================
void MLIRGen::visit(SimpleType& node) { (void)node; }
void MLIRGen::visit(ArrayType& node) { (void)node; }
void MLIRGen::visit(TupleType& node) { (void)node; }
void MLIRGen::visit(FunctionType& node) { (void)node; }
void MLIRGen::visit(OptionalType& node) { (void)node; }
void MLIRGen::visit(GenericType& node) { (void)node; }

} // namespace nyx
