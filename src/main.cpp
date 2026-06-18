#include "select_layer.hpp"
#include "engine/core/app.hpp"

int main() {
    App::setup(GraphicsAPI::Vulkan);
    App* app = App::get();
    // app->setVsyncMode(VsyncMode::Mailbox);
    app->setVsyncMode(VsyncMode::Disabled);
    app->getWindow()->setTitle("dsda++");
    app->addLayer(std::make_unique<SelectLayer>());
    app->run();
    return 0;
}