#pragma once
#include <Geode/Geode.hpp>

class decomp_PlayLayer : public PlayLayer {
public:
    void optimized_updateVisibility(float delta);

    void decomp_applyEnterEffect(GameObject* object, int enterType, bool isRight);
};