#include "llvm/Pass.h"
#include "llvm/IR/Module.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"

// clang-19 -fpass-plugin=build/skeleton/SkeletonPass.so src/main.c
// clang-19 -emit-llvm -S -o - src/main.c

using namespace llvm;

namespace {

struct SkeletonPass : public PassInfoMixin<SkeletonPass> {
    PreservedAnalyses run(Module &M, ModuleAnalysisManager &AM) {
        for (auto &F : M) {
            // errs() is LLVM-provided C++ output stream 
            // errs() << "I saw a function called " << F.getName() << "!\n";
            // errs() << "Function body:\n" << F << "\n";

            // Add declaration -> void logop(int i)
            LLVMContext& Ctx = F.getContext();
            FunctionCallee logFunc = F.getParent()->getOrInsertFunction(
                "logop", Type::getVoidTy(Ctx), Type::getInt32Ty(Ctx));
            
            bool enabled = false;

            for (auto& B : F) {
                // errs() << "Basic block:\n" << B << "\n";
                for (auto& I : B) {
                    // errs() << "Instruction: " << I << "\n";
                    // dyn_cast<T>() is LLVM's own type-checking and casting utility -> downcast
                    // Value <- User <- Instruction <- BinaryOperator

                    if (auto* CI = dyn_cast<CallInst>(&I)) {
                        Function* callee = CI->getCalledFunction();

                        if (!callee) {
                            continue;
                        }

                        // Annotation information by Magic functions
                        // Another option is Clang's built-in annotation syntax 
                        // 1. function level __attribute__((annotate()))
                        // 2. expression level __builtin_annotation
                        if (callee->getName() == "enable_instrumentation") {
                            enabled = true;
                        }

                        if (callee->getName() == "disable_instrumentation") {
                            enabled = false;
                        }
                    }

                    if (enabled) {
                        if (auto* op = dyn_cast<BinaryOperator>(&I)) {
                            // errs() << "Binary Instruction: " << *op << "\n";
                            
                            // Insert at the point where the instruction `op` appears.
                            IRBuilder<> builder(op);

                            builder.SetInsertPoint(&B, ++builder.GetInsertPoint());

                            // Insert a call to our function
                            Value* args[] = {op};
                            builder.CreateCall(logFunc, args);
                            
                            // Replace first BinaryOp with mul
                            // Value* lhs = op->getOperand(0);
                            // Value* rhs = op->getOperand(1);
                            // Value* mul = builder.CreateMul(lhs, rhs);

                            // for (auto& U : op->uses()) {
                            //     // errs() << "Instruction: " << *op << "\n";
                            //     User* user = U.getUser();
                            //     user->setOperand(U.getOperandNo(), mul);
                            // }

                            return PreservedAnalyses::none();
                        }
                    }
                }
            }
        }
        return PreservedAnalyses::all();
    };
};

}

extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo() {
    return {
        .APIVersion = LLVM_PLUGIN_API_VERSION,
        .PluginName = "Skeleton pass",
        .PluginVersion = "v0.1",
        .RegisterPassBuilderCallbacks = [](PassBuilder &PB) {
            PB.registerPipelineStartEPCallback(
                [](ModulePassManager &MPM, OptimizationLevel Level) {
                    MPM.addPass(SkeletonPass());
                });
        }
    };
}
