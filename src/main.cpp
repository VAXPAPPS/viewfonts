/// @file main.cpp
/// @brief VAXP ViewFonts entry point.

#include "core/i18n.hpp"
#include "enki/app/app.hpp"
#include "enki/rendering/color.hpp"
#include "ui/viewfonts_app.hpp"

#include <memory>
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    std::vector<std::string> initial_files;
    for (int i = 1; i < argc; ++i) {
        if (argv[i] && argv[i][0] != '\0') {
            initial_files.emplace_back(argv[i]);
        }
    }

    vfonts::i18n::initialize();

    enki::AppConfig config;
    config.title       = vfonts::i18n::tr("ViewFonts");
    config.app_id      = "org.vaxp.viewfonts";
    config.width       = 1060;
    config.height      = 720;
    config.enable_csd  = true;
    config.enable_blur = true;
    config.clear_color = enki::Colors::Transparent;

    return enki::runApp(std::make_shared<vfonts::ViewFontsApp>(std::move(initial_files)), config);
}
