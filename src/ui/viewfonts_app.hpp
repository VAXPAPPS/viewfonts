#pragma once
/// @file viewfonts_app.hpp
/// @brief VAXP ViewFonts — Sovereign ENKI reactive font viewer & manager root widget.

#include "enki/tree/widget.hpp"
#include "enki/state/state.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace vfonts {

class ViewFontsApp : public enki::StatefulWidget {
public:
    std::vector<std::string> initial_files;

    explicit ViewFontsApp(std::vector<std::string> files = {})
        : StatefulWidget(enki::Key::string("vfonts_root")),
          initial_files(std::move(files)) {}

    [[nodiscard]] std::unique_ptr<enki::State> createState() override;
    [[nodiscard]] std::string_view typeName() const override { return "ViewFontsApp"; }
};

} // namespace vfonts

