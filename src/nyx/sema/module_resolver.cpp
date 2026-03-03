#include "module_resolver.h"
#include "../parser/parser.h"
#include "../lexer/lexer.h"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace nyx {

ModuleResolver::ModuleResolver(DiagnosticEngine& diagnostics, const std::string& rootDir)
    : diagnostics_(diagnostics), rootDir_(rootDir) {}

std::string ModuleResolver::pathToKey(const std::vector<std::string>& modulePath) const {
    if (modulePath.empty()) {
        return "";
    }
    std::string key = modulePath[0];
    for (size_t i = 1; i < modulePath.size(); ++i) {
        key += "::" + modulePath[i];
    }
    return key;
}

std::string ModuleResolver::getDirectory(const std::string& filePath) const {
    size_t lastSlash = filePath.find_last_of("/\\");
    if (lastSlash == std::string::npos) {
        return ".";
    }
    return filePath.substr(0, lastSlash);
}

std::optional<std::string> ModuleResolver::findModuleFile(
    const std::string& dir, 
    const std::string& moduleName
) const {
    namespace fs = std::filesystem;
    
    // Try various file locations
    std::vector<std::string> candidates = {
        dir + "/" + moduleName + ".nyx",
        dir + "/" + moduleName + "/mod.nyx",
    };
    
    for (const auto& candidate : candidates) {
        if (fs::exists(candidate)) {
            return candidate;
        }
    }
    
    return std::nullopt;
}

std::optional<std::string> ModuleResolver::resolveModulePath(
    const std::vector<std::string>& modulePath, 
    const std::string& currentFile
) {
    if (modulePath.empty()) {
        return std::nullopt;
    }
    
    // Start from the directory of the current file
    std::string baseDir = getDirectory(currentFile);
    if (baseDir.empty() || baseDir == ".") {
        baseDir = rootDir_;
    }
    
    // Handle relative imports (starting with ::)
    if (modulePath[0].empty()) {
        baseDir = rootDir_;
    }
    
    // Build the path by walking through the module components
    std::string currentDir = baseDir;
    for (size_t i = modulePath[0].empty() ? 1 : 0; i < modulePath.size(); ++i) {
        const auto& part = modulePath[i];
        
        // Try to find the module file in the current directory
        auto filePath = findModuleFile(currentDir, part);
        if (filePath) {
            // Check if this is the final component (file) or intermediate (directory)
            if (i == modulePath.size() - 1) {
                return filePath;
            }
            // It's an intermediate component - it must be a directory
            if (std::filesystem::is_directory(*filePath)) {
                currentDir = *filePath;
            } else {
                // Found a file but we expected a directory for intermediate component
                return std::nullopt;
            }
            continue;
        }
        
        // Try as subdirectory
        std::string subdir = currentDir + "/" + part;
        if (std::filesystem::is_directory(subdir)) {
            currentDir = subdir;
            continue;
        }
        
        // Module not found
        return std::nullopt;
    }
    
    // If we get here, we need a final file
    return findModuleFile(currentDir, modulePath.back());
}

std::shared_ptr<LoadedModule> ModuleResolver::loadModule(const std::string& filePath) {
    // Get canonical file path to handle different relative paths pointing to same file
    std::string canonicalPath;
    try {
        canonicalPath = std::filesystem::canonical(filePath).string();
    } catch (const std::filesystem::filesystem_error&) {
        // If canonical path fails, use the original path
        canonicalPath = filePath;
    }
    
    // Check if this file is already loaded (via any path)
    auto existingIt = filePathToModuleKey_.find(canonicalPath);
    if (existingIt != filePathToModuleKey_.end()) {
        // Return the already-loaded module
        auto moduleIt = moduleCache_.find(existingIt->second);
        if (moduleIt != moduleCache_.end()) {
            return moduleIt->second;
        }
    }
    
    // Derive module name from file path (for cache key)
    // e.g., "/home/user/project/foo/bar.nyx" -> "foo::bar"
    std::string moduleKey = pathToKey({canonicalPath});
    
    // Read the file
    std::ifstream file(filePath);
    if (!file.is_open()) {
        diagnostics_.report(DiagnosticLevel::Error, "Cannot open module file: " + filePath, SourceLocation());
        return nullptr;
    }
    
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string source = buffer.str();
    
    // Create the module entry (even before parsing for circular dep detection)
    auto module = std::make_shared<LoadedModule>(canonicalPath, canonicalPath);
    moduleCache_[moduleKey] = module;
    filePathToModuleKey_[canonicalPath] = moduleKey;
    
    // Parse the module
    Lexer lexer(source, filePath, diagnostics_);
    auto tokens = lexer.tokenize();
    Parser parser(tokens, diagnostics_);
    
    auto ast = parser.parse();
    if (!ast) {
        diagnostics_.report(DiagnosticLevel::Error, "Failed to parse module: " + filePath, SourceLocation());
        // Remove failed module from cache to allow retry after fixing errors
        moduleCache_.erase(moduleKey);
        filePathToModuleKey_.erase(canonicalPath);
        return nullptr;
    }
    
    module->ast = std::move(ast);
    module->isLoaded = true;
    
    return module;
}

std::shared_ptr<LoadedModule> ModuleResolver::getLoadedModule(
    const std::vector<std::string>& modulePath
) {
    auto key = pathToKey(modulePath);
    auto it = moduleCache_.find(key);
    if (it != moduleCache_.end()) {
        return it->second;
    }
    return nullptr;
}

bool ModuleResolver::isModuleLoaded(const std::vector<std::string>& modulePath) const {
    auto key = pathToKey(modulePath);
    return moduleCache_.find(key) != moduleCache_.end();
}

void ModuleResolver::setCurrentModule(const std::vector<std::string>& modulePath) {
    currentModule_ = modulePath;
}

void ModuleResolver::clearCurrentModule() {
    currentModule_.clear();
}

bool ModuleResolver::isCircularDependency(const std::vector<std::string>& modulePath) const {
    if (currentModule_.empty()) {
        return false;
    }
    
    // Build key for the requested module
    std::string requestedKey = pathToKey(modulePath);
    
    // Check if the exact same module is being loaded (direct circular import)
    std::string currentKey = pathToKey(currentModule_);
    if (currentKey == requestedKey) {
        return true;
    }
    
    // Check for transitive circular dependencies by comparing path prefixes
    // If modulePath is a prefix of currentModule_ (or vice versa), we have a cycle
    // Example: loading "a::b" while already loading "a::b::c" is circular
    
    // Check if current module is a prefix of requested path (we're loading a parent)
    size_t minSize = std::min(currentModule_.size(), modulePath.size());
    for (size_t i = 0; i < minSize; ++i) {
        if (currentModule_[i] != modulePath[i]) {
            // Paths diverge, not a circular dependency
            return false;
        }
    }
    
    // If we get here, one path is a prefix of the other - this is circular
    return true;
}

} // namespace nyx
