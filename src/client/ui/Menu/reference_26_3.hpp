// Geometry and drawing translated from 26.3/SkeetMenu.java.
int rp(float v) { return (int)std::lround(v * state->dpi); }
unsigned gs(int r, int g, int b) {
  return 0xff000000u | std::min(r + 2, 255) | (std::min(g + 2, 255) << 8) |
         (std::min(b + 2, 255) << 16);
}
constexpr unsigned refText = 0xffcbcbcb;
unsigned refAccent(){return weaver::theme::p().accent.u32();}
unsigned refAccentEnd(){return weaver::theme::accentB(weaver::theme::current()).mix(weaver::color::rgb(0,0,0),.35f).u32();}
class ReferenceCheckbox final : public su::Checkbox {
public:
  using su::Checkbox::Checkbox;
  void draw(su::RenderQueue &q, ::skeet::Point o, unsigned) const override {
    auto b = geometry.bounds;
    int x = o.x + b.x, y = o.y + b.y;
    unsigned a = value && *value ? refAccent()
                 : hovered       ? gs(83, 83, 83)
                                 : gs(75, 75, 75),
             z = value && *value ? refAccentEnd()
                 : hovered       ? gs(58, 58, 58)
                                 : gs(51, 51, 51);
    q.rectangle_outline({x - rp(1), y - rp(1), rp(10), rp(10), gs(0, 0, 0)},
                        rp(1));
    q.vertical_gradient({x, y, rp(8), rp(8), a, z});
    q.text(x + rp(25), y - rp(4), enabled ? refText : 0x50cbcbcb, 0, 0, name);
  }
};
class ReferenceSlider final : public su::Slider {
public:
  using su::Slider::Slider;
  bool hit_test(::skeet::Point p) const override {
    auto b = geometry.bounds;
    return p.x >= b.x - rp(1) && p.x <= b.x + b.width && p.y >= b.y + rp(20) &&
           p.y <= b.y + rp(29);
  }
  void draw(su::RenderQueue &q, ::skeet::Point o, unsigned) const override {
    auto b = geometry.bounds;
    int x = o.x + b.x, y = o.y + b.y, bar = y + rp(21);
    float ratio = maximum == minimum
                      ? 0
                      : std::clamp(float((value ? *value : minimum) - minimum) /
                                       (maximum - minimum),
                                   0.f, 1.f);
    int fill = (int)(b.width * ratio);
    q.rectangle_outline(
        {x - rp(1), bar - rp(1), b.width + rp(2), rp(9), gs(0, 0, 0)}, rp(1));
    q.vertical_gradient(
        {x, bar, b.width, rp(7), gs(52, 52, 52), gs(68, 68, 68)});
    if (fill)
      q.vertical_gradient(
          {x, bar, fill, rp(7), refAccent(), refAccentEnd()});
    q.text(x, y, refText, 0, 0, name);
    std::u16string text((char16_t *)value_text.data());
    for (int dx = -1; dx <= 0; ++dx)
      for (int dy = -1; dy <= 0; ++dy)
        q.text(x + fill + rp(1 + dx), bar + rp(8 + dy), 0xff000000, 0x11,
               b.width, text);
    q.text(x + fill + rp(1), bar + rp(8), refText, 0x11, b.width, text);
  }
};
class ReferenceButton final : public su::Button {
public:
  using su::Button::Button;
  void draw(su::RenderQueue &q, ::skeet::Point o, unsigned) const override {
    auto b = geometry.bounds;
    int x = o.x + b.x, y = o.y + b.y;
    auto a = held      ? gs(30, 30, 30)
             : hovered ? gs(40, 40, 40)
                       : gs(35, 35, 35),
         z = held      ? gs(15, 15, 15)
             : hovered ? gs(30, 30, 30)
                       : gs(25, 25, 25);
    q.vertical_gradient({x, y, b.width, rp(24), a, z});
    q.rectangle_outline(
        {x - rp(1), y - rp(1), b.width + rp(2), rp(27), gs(0, 0, 0)}, rp(1));
    q.rectangle_outline({x, y, b.width, rp(25), gs(50, 50, 50)}, rp(1));
    q.text(x + b.width / 2, y + rp(12), refText, 0x11, b.width, name);
  }
};
class ReferenceCombo final : public su::ComboBox {
public:
  using su::ComboBox::ComboBox;
  void draw(su::RenderQueue &q, ::skeet::Point o, unsigned) const override {
    auto b = geometry.bounds;
    int x = o.x + b.x, y = o.y + b.y, bar = y + rp(20);
    q.text(x, y, refText, 0, 0, name);
    q.rectangle_outline(
        {x - rp(1), bar - rp(1), b.width + rp(2), rp(25), gs(0, 0, 0)}, rp(1));
    q.rectangle({x, bar, b.width, rp(23),
                 hovered || open ? gs(40, 40, 40) : gs(35, 35, 35)});
    if (selected_item < options.size())
      q.text(x + rp(9), bar + rp(4), refText, 0, b.width - rp(20),
             options[selected_item].name);
    int arrow = x + b.width - rp(15);
    for (int i = 1; i <= 3; ++i)
      q.rectangle({arrow + rp(i), bar + rp(8 + i), rp(7 - 2 * i), rp(1),
                   gs(152, 152, 152)});
    if (!open)
      return;
    auto reset = q.is_bounds_reset();
    auto bounds = q.get_bounds();
    q.reset_bounds(false);
    int top = y + b.height + rp(1),
        count = (int)std::min<size_t>(8, options.size()),
        offset = scroll.enabled ? scroll.position / row_height : 0;
    q.rectangle({x, top, b.width, count * row_height, gs(35, 35, 35)});
    q.rectangle_outline({x - rp(1), top - rp(1), b.width + rp(2),
                         count * row_height + rp(2), gs(0, 0, 0)},
                        rp(1));
    for (int i = 0; i < count && i + offset < (int)options.size(); ++i) {
      int index = i + offset;
      if (i == hovered_item)
        q.rectangle(
            {x, top + i * row_height, b.width, row_height, gs(25, 25, 25)});
      q.text(x + rp(9), top + i * row_height + rp(3),
             index == (int)selected_item ? refAccent() : refText,
             (index == (int)selected_item || i == hovered_item) ? 1 : 0,
             b.width - rp(20), options[index].name);
    }
    if (reset)
      q.set_bounds(bounds);
    else
      q.reset_bounds(false);
  }
};
class ReferenceCategory final : public su::Category {
public:
  using su::Category::Category;
  void draw(su::RenderQueue &q, ::skeet::Point o,
            unsigned accent) const override {
    auto b = geometry.bounds;
    int x = o.x + b.x, y = o.y + b.y;
    auto utf = utf8(name);
    int tw = (int)fonts[1]
                 ->CalcTextSizeA(fonts[1]->FontSize, 10000, 0, utf.c_str())
                 .x;
    auto line = [&](int x1, int y1, int x2, int y2, unsigned c) {
      q.rectangle({x1, y1, x2 - x1 + rp(1), y2 - y1 + rp(1), c});
    };
    line(x, y, x + rp(12), y, gs(0, 0, 0));
    line(x + rp(16) + tw, y, x + b.width, y, gs(0, 0, 0));
    line(x + b.width, y, x + b.width, y + b.height, gs(0, 0, 0));
    line(x, y + b.height, x + b.width, y + b.height, gs(0, 0, 0));
    line(x, y, x, y + b.height, gs(0, 0, 0));
    line(x + rp(1), y + rp(1), x + rp(12), y + rp(1), gs(48, 48, 48));
    line(x + rp(16) + tw, y + rp(1), x + b.width - rp(1), y + rp(1),
         gs(48, 48, 48));
    line(x + b.width - rp(1), y + rp(1), x + b.width - rp(1),
         y + b.height - rp(1), gs(48, 48, 48));
    line(x + rp(1), y + b.height - rp(1), x + b.width - rp(1),
         y + b.height - rp(1), gs(48, 48, 48));
    line(x + rp(1), y + rp(1), x + rp(1), y + b.height - rp(1), gs(48, 48, 48));
    q.text(x + rp(14), y - rp(6), gs(203, 203, 203), 1, 0, name);
    for (auto *child : draw_order())
      if (child->visible)
        child->draw(q, {x, y}, accent);
  }
};
