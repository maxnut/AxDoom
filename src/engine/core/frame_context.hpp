#pragma once

class Input;

struct FrameContext {
    Input& input;
    double dt = 0;
};