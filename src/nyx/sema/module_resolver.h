#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <optional>

namespace nyx {

// Forward declarations
class Program;
class Parser;
class DiagnosticEngine;

/// Represents a loaded module with its AST and metadata
struct LoadedModule {
    std::string path;                    // Full file path to the module
    std::string name;                    // Module name (e.g., "foo::bar")
    std::unique_ptr<Program> ast;        // Parsed AST of the module
    bool isLoaded = false;              // Whether the module has been fully processed
    
    LoadedModule(std::string path, std::string name) 
        : path(std::move(path)), name(std::move(name)) {}
};

/// Resolves module paths to file paths and loads modules
class ModuleResolver {
public:
    ModuleResolver(DiagnosticEngine& diagnostics, const std::string& rootDir);
    
    /// Resolve a module path to a file path
    /// @param modulePath The module path (e.g., "foo::bar")
    /// @param currentFile The file that contains the import (for relative resolution)
    /// @return The resolved file path, or empty if not found
    std::optional<std::string> resolveModulePath(
        const std::vector<std::string>& modulePath, 
        const std::string& currentFile
    );
    
    /// Load and parse a module from a file
    /// @param filePath The path to the module file
    /// @return The loaded module, or nullptr on error
    std::shared_ptr<LoadedModule> loadModule(const std::string& filePath);
    
    /// Get a loaded module by name
    /// @param modulePath The module path components
    /// @return The loaded module if already loaded
    std::shared_ptr<LoadedModule> getLoadedModule(const std::vector<std::string>& modulePath);
    
    /// Check if a module is already loaded
    bool isModuleLoaded(const std::vector<std::string>& modulePath) const;
    
    /// Set the current module being processed (for circular dependency detection)
    void setCurrentModule(const std::vector<std::string>& modulePath);
    
    /// Clear the current module (after processing)
    void clearCurrentModule();
    
    /// Check if we're in a circular dependency
    bool isCircularDependency(const std::vector<std::string>& modulePath) const;
    
    /// Get the root directory for module resolution
    const std::string& getRootDir() const { return rootDir_; }

private:
    DiagnosticEngine& diagnostics_;
    std::string rootDir_;
    
    // Cache of loaded modules: module path -> loaded module
    std::unordered_map<std::string, std::shared_ptr<LoadedModule>> moduleCache_;
    
    // Mapping from canonical file path to module path for deduplication
    std::unordered_map<std::string, std::string> filePathToModuleKey_;
    
    // Currently loading module (for circular dependency detection)
    std::vector<std::string> currentModule_;
    
    // Helper to convert module path to cache key
    std::string pathToKey(const std::vector<std::string>& modulePath) const;
    
    // Try to find a module file with various extensions
    std::optional<std::string> findModuleFile(
        const std::string& dir, 
        const std::string& moduleName
    ) const;
    
    // Get the directory containing a file
    std::string getDirectory(const std::string& filePath) const;
};

} // namespace nyx
