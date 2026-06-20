#pragma once

#include "engine/core/layer.hpp"

class SelectLayer : public Layer {
public:
	void onInit() override;
	void gui() override;

private:
	int m_compLevel = 9;
    
};