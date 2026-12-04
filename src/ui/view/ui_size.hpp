#ifndef __UI_VIEW_UI_SIZE_HPP__
#define __UI_VIEW_UI_SIZE_HPP__

/** A size in pixels. */
struct UiSize {
    int w;
    int h;

    // C++17: no defaulted comparison
    bool operator==(const UiSize& other) const { return w == other.w && h == other.h; }
    bool operator!=(const UiSize& other) const { return !(*this == other); }
};

#endif
