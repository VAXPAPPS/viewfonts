#pragma once
/// @file native_file_dialog.hpp
/// @brief Asynchronous native OS font file picker via XDG Desktop Portal (D-Bus)
///        with automatic zenity / kdialog fallback.

#include <functional>
#include <string>
#include <vector>

namespace vfonts {

/// Opens native OS file chooser to pick one or more font files (.ttf, .otf, .ttc, .woff2).
void openFontFilesDialog(std::function<void(std::vector<std::string>)> on_done);

} // namespace vfonts
