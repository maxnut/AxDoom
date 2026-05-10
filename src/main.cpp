#include "select_layer.hpp"
#include "engine/core/app.hpp"

int main() {
    App::setAPI(GraphicsAPI::Vulkan);
    App* app = App::get();
    app->setTargetFPS(35);
    app->getWindow()->setTitle("doom-render");
    app->setCurrentLayer(std::make_unique<SelectLayer>());
    app->run();
    return 0;
}