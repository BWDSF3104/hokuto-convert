#pragma once

#include <string>

// runner_config/settings.ini loader.
//
// Applies user-facing settings to the process environment at startup, before
// runtime initialization. Resolution per key:
//
//     environment variable (already set)  >  settings.ini value  >  runner default
//
//   - A key already present in the environment is never overwritten.
//   - A key left commented out / absent uses the runner's built-in default.
//   - A value that fails its type check is rejected for that key only (the
//     runner default applies) and reported at startup.
//
// Values are published with _putenv_s so the runner's own std::getenv calls
// observe them within the same process.
namespace hokuto_config
{
    // Default settings file path, relative to the working directory.
    std::string DefaultConfigPath();

    // Parse DefaultConfigPath() (when present) and apply valid values to unset
    // environment variables. Intended to be called once at startup, before
    // runtime.initialize(). Never throws; prints a "[settings]" summary.
    void LoadSettings();
} // namespace hokuto_config