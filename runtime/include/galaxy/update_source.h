// SPDX-FileCopyrightText: 2026 Local-Toaster-Dealer
// SPDX-License-Identifier: GPL-3.0-only
// Where Nebula's updater reads releases, metadata and packages: this fork only. No address of the original upstream
// repository is kept here or used as a fallback.
#pragma once

#include <string_view>

namespace galaxy::update_source {

inline constexpr std::string_view kRepository = "Local-Toaster-Dealer/nebula";
inline constexpr std::string_view kReleasesUrl = "https://api.github.com/repos/Local-Toaster-Dealer/nebula/releases?per_page=30";
// Every package, manifest and signature an update downloads must be a release asset of the fork.
inline constexpr std::string_view kReleaseDownloadPrefix = "https://github.com/Local-Toaster-Dealer/nebula/releases/download/";
// A release whose notes carry this exact line is built with the x86-64 SSE2 baseline tier (no SSE4.2, AVX or AVX2
// required). A release without it is not offered and never installed: its binaries were not built for a CPU without SSE4.2.
inline constexpr std::string_view kX86_64BaselineMarker = "<!-- nebula-x86-64-baseline: sse2 -->";

}  // namespace galaxy::update_source
