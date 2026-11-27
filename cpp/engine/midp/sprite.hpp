// javax.microedition.lcdui.game.Sprite / Layer: the subset the games use
// (Sprite(Image, frameWidth, frameHeight), setFrame, getRawFrameCount, setPosition, paint).
#pragma once
#include "midp/graphics.hpp"

namespace midp {

class Sprite {
public:
    Sprite(ImagePtr img, int fw, int fh) : img_(std::move(img)), fw_(fw), fh_(fh) {
        cols_ = img_ && fw > 0 ? img_->getWidth() / fw : 0;
        int rows = img_ && fh > 0 ? img_->getHeight() / fh : 0;
        count_ = cols_ * rows;
    }
    void setFrame(int f) { if (f >= 0 && f < count_) frame_ = f; }  // Java throws IndexOutOfBounds
    int getFrame() const { return frame_; }
    int getRawFrameCount() const { return count_; }
    void setPosition(int x, int y) { x_ = x; y_ = y; }
    int getX() const { return x_; }
    int getY() const { return y_; }
    void setVisible(bool v) { visible_ = v; }
    void paint(Graphics& g) const {
        if (!visible_ || !img_ || cols_ == 0) return;
        g.drawRegion(img_.get(), (frame_ % cols_) * fw_, (frame_ / cols_) * fh_, fw_, fh_, TRANS_NONE, x_, y_, TOP | LEFT);
    }

private:
    ImagePtr img_;
    int fw_, fh_, cols_ = 0, count_ = 0, frame_ = 0, x_ = 0, y_ = 0;
    bool visible_ = true;
};

} // namespace midp
