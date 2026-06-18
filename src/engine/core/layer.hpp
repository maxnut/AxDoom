#pragma once

class Layer {
public:
    virtual ~Layer() = default;

    virtual void update() {};
    virtual void draw() {};
    virtual void gui() {};

    virtual void onInit() {}
    virtual void onDestroy() {}
};