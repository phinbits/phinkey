#pragma once

#include "win.h"

#include <optional>
#include <vector>

namespace vkey {

struct Column {
  const wchar_t *title;
  int percent;
};

using Row = std::vector<std::wstring>;

void add_columns(HWND list, const std::vector<Column> &columns);

// Shows these rows instead of the old ones, and selects one of them.
void set_rows(HWND list, const std::vector<Row> &rows, std::optional<size_t> selected);
void set_row(HWND list, size_t index, const Row &row);

std::optional<size_t> selected_row(HWND list);
void select_row(HWND list, std::optional<size_t> index);

}  // namespace vkey
