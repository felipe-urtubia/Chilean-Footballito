#pragma once

// Single source of truth for the version shown by the game UI and shared by
// future release tooling.
namespace footballito {

inline constexpr char kVersion[] = "v0.1.2.3-alpha";

#ifdef _WIN32
inline constexpr wchar_t kVersionWide[] = L"v0.1.2.3-alpha";
#endif

}  // namespace footballito
