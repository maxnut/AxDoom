#include "select_layer.hpp"
#include "engine/core/app.hpp"

int main() {
    App::setup(GraphicsAPI::Vulkan, RenderMode::Forward);
    App* app = App::get();
    app->getWindow()->setTitle("doom-render");
    app->setCurrentLayer(std::make_unique<SelectLayer>());
    app->run();
    return 0;
}