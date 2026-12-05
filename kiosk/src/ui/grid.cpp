#include "ui/grid.h"

#include "domain/text.h"
#include "ui/format.h"
#include "ui/icons.h"
#include "ui/theme.h"

namespace ui {
namespace {

constexpr int kColumns = 2;
constexpr int kGap = 8;

// kCellHeight fits the weather asset (40 by 40, its own size; an image is never
// scaled here) over a 14-point label, with the cell's padding either side. Three
// rows land inside 240 pixels, so six utilities show at once and the rest scroll.
constexpr lv_coord_t kCellHeight = 68;

lv_obj_t* makeLabel(lv_obj_t* parent, const char* text, lv_color_t color,
                    const lv_font_t* font) {
  lv_obj_t* label = lv_label_create(parent);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_color(label, color, 0);
  lv_obj_set_style_text_font(label, font, 0);
  return label;
}

}  // namespace

Grid::Grid() : sink_{nullptr, nullptr}, page_(nullptr), count_(0) {
  for (uint8_t i = 0; i < domain::kMaxTiles; ++i) {
    cells_[i] = Cell{};
  }
}

void Grid::begin(lv_obj_t* parent) {
  page_ = lv_obj_create(parent);
  lv_obj_remove_style_all(page_);
  lv_obj_set_size(page_, theme::kScreenWidth, theme::kScreenHeight);
  lv_obj_set_pos(page_, 0, 0);
  lv_obj_set_style_bg_color(page_, theme::background(), 0);
  lv_obj_set_style_bg_opa(page_, LV_OPA_COVER, 0);
  // The page is scrollable so an eighth utility is reachable rather than dropped.
  lv_obj_add_flag(page_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(page_, LV_DIR_VER);
}

void Grid::bind(const Sink& sink) { sink_ = sink; }

void Grid::apply(const domain::ViewModel& model) {
  // A change of entry count, name, or kind means the widgets no longer match
  // config, so they are rebuilt. Anything else is a repaint of the cells whose
  // revision moved.
  bool structureChanged = model.count != count_;
  for (uint8_t i = 0; !structureChanged && i < model.count; ++i) {
    if (!domain::equalText(cells_[i].name, model.tiles[i].name) ||
        cells_[i].kind != model.tiles[i].kind) {
      structureChanged = true;
    }
  }

  if (structureChanged) {
    rebuild(model);
    return;
  }

  for (uint8_t i = 0; i < model.count; ++i) {
    if (cells_[i].revision != model.tiles[i].revision ||
        !domain::equalText(cells_[i].title, model.tiles[i].title)) {
      paintCell(cells_[i], model.tiles[i]);
    }
  }
}

void Grid::rebuild(const domain::ViewModel& model) {
  lv_obj_clean(page_);
  for (uint8_t i = 0; i < domain::kMaxTiles; ++i) {
    cells_[i] = Cell{};
  }

  count_ = model.count;
  if (model.count == 0) {
    return;
  }

  const lv_coord_t cellWidth =
      (theme::kScreenWidth - kGap * (kColumns + 1)) / kColumns;
  const int rows = (model.count + kColumns - 1) / kColumns;
  const lv_coord_t contentHeight =
      static_cast<lv_coord_t>(kGap + rows * (kCellHeight + kGap));
  lv_obj_set_size(page_, theme::kScreenWidth,
                  contentHeight > theme::kScreenHeight ? contentHeight
                                                       : theme::kScreenHeight);

  for (uint8_t i = 0; i < model.count; ++i) {
    const domain::TileView& tile = model.tiles[i];
    Cell& cell = cells_[i];
    cell.owner = this;
    domain::copyText(cell.name, tile.name);
    cell.kind = tile.kind;

    cell.box = lv_obj_create(page_);
    lv_obj_set_size(cell.box, cellWidth, kCellHeight);
    lv_obj_set_pos(cell.box, kGap + (i % kColumns) * (cellWidth + kGap),
                   kGap + (i / kColumns) * (kCellHeight + kGap));
    lv_obj_set_style_bg_color(cell.box, theme::panel(), 0);
    lv_obj_set_style_radius(cell.box, 6, 0);
    lv_obj_set_style_border_width(cell.box, 0, 0);
    lv_obj_set_style_pad_all(cell.box, theme::kTilePadding, 0);
    lv_obj_set_style_bg_color(cell.box, theme::background(), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_flag(cell.box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(cell.box, &Grid::onCellClicked, LV_EVENT_CLICKED, &cell);

    // The icon is either generated artwork or a font glyph. Both are coloured by
    // the theme, so a palette change does not mean regenerating an asset.
    const Icon icon = kindIcon(cell.kind);
    if (icon.image != nullptr) {
      lv_obj_t* image = lv_img_create(cell.box);
      lv_img_set_src(image, icon.image);
      lv_obj_set_style_img_recolor(image, theme::accent(), 0);
      lv_obj_set_style_img_recolor_opa(image, LV_OPA_COVER, 0);
      lv_obj_align(image, LV_ALIGN_TOP_MID, 0, 0);
      cell.icon = image;
    } else {
      cell.icon = makeLabel(cell.box, icon.glyph != nullptr ? icon.glyph : "",
                            theme::accent(), &lv_font_montserrat_24);
      lv_obj_align(cell.icon, LV_ALIGN_TOP_MID, 0, 0);
    }

    cell.label = makeLabel(cell.box, tile.title, theme::text(), &lv_font_montserrat_14);
    lv_obj_align(cell.label, LV_ALIGN_BOTTOM_MID, 0, 0);

    // A stale or failed utility still has an icon, and the marker says so before
    // the view is opened.
    cell.warning = makeLabel(cell.box, "", theme::warning(), &lv_font_montserrat_14);
    lv_obj_align(cell.warning, LV_ALIGN_TOP_RIGHT, 0, 0);

    paintCell(cell, tile);
  }
}

void Grid::paintCell(Cell& cell, const domain::TileView& tile) {
  if (!domain::equalText(cell.title, tile.title)) {
    domain::copyText(cell.title, tile.title);
    lv_label_set_text(cell.label, cell.title);
  }
  lv_label_set_text(cell.warning, warningGlyph(tile.status));
  if (tile.status == domain::Status::current) {
    lv_obj_add_flag(cell.warning, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(cell.warning, LV_OBJ_FLAG_HIDDEN);
  }
  cell.revision = tile.revision;
}

void Grid::show(bool visible) {
  // Nothing to do when the page is already in the asked-for state.
  if (page_ == nullptr || visible == !lv_obj_has_flag(page_, LV_OBJ_FLAG_HIDDEN)) {
    return;
  }
  if (visible) {
    lv_obj_clear_flag(page_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(page_, LV_OBJ_FLAG_HIDDEN);
  }
}

void Grid::onCellClicked(lv_event_t* event) {
  Cell* cell = static_cast<Cell*>(lv_event_get_user_data(event));
  if (cell == nullptr || cell->owner == nullptr) {
    return;
  }
  Grid& grid = *cell->owner;
  if (grid.sink_.open == nullptr) {
    return;
  }
  grid.sink_.open(grid.sink_.context, cell->name);
}

}  // namespace ui
