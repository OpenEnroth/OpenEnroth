#pragma once

#include <memory>

#include "GUI/Widgets/Widget.h"

class Actor;
class GraphicsImage;

/**
 * Bar of a monster's hit points, with its end caps outside the widget. The bar is as long as the monster's full hit
 * points, from 25 to 200 art pixels, and it's green, yellow or red by the share of them that the monster has left.
 *
 * @offset 0x41AF52
 */
class MonsterHealthBar : public Widget {
 public:
    explicit MonsterHealthBar(const Actor &actor);
    virtual ~MonsterHealthBar() override;

    [[nodiscard]] int length() const {
        return _length;
    }

    virtual void paint(Renderer *renderer) override;

 private:
    std::shared_ptr<GraphicsImage> _bar;
    int _length = 0;
    int _filled = 0;
};
