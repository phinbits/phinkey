#include "list_view.h"

#include <commctrl.h>

namespace vkey {

void add_columns(HWND list, const std::vector<Column> &columns) {
  ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
  RECT area{};
  GetClientRect(list, &area);
  const int width = area.right - GetSystemMetricsForDpi(SM_CXVSCROLL, GetDpiForWindow(list));
  int index = 0;
  for (const Column &column : columns) {
    LVCOLUMNW info{};
    info.mask = LVCF_TEXT | LVCF_WIDTH;
    info.pszText = const_cast<wchar_t *>(column.title);
    info.cx = width * column.percent / 100;
    ListView_InsertColumn(list, index++, &info);
  }
}

void set_row(HWND list, size_t index, const Row &row) {
  for (size_t column = 0; column < row.size(); ++column) {
    ListView_SetItemText(list, static_cast<int>(index), static_cast<int>(column),
                         const_cast<wchar_t *>(row[column].c_str()));
  }
}

void set_rows(HWND list, const std::vector<Row> &rows, std::optional<size_t> selected) {
  SendMessageW(list, WM_SETREDRAW, FALSE, 0);
  ListView_DeleteAllItems(list);
  for (size_t i = 0; i < rows.size(); ++i) {
    LVITEMW item{};
    item.iItem = static_cast<int>(i);
    ListView_InsertItem(list, &item);
    set_row(list, i, rows[i]);
  }
  select_row(list, selected);
  SendMessageW(list, WM_SETREDRAW, TRUE, 0);
  InvalidateRect(list, nullptr, TRUE);
}

std::optional<size_t> selected_row(HWND list) {
  const int index = ListView_GetNextItem(list, -1, LVNI_SELECTED);
  return index < 0 ? std::nullopt : std::optional(static_cast<size_t>(index));
}

void select_row(HWND list, std::optional<size_t> index) {
  constexpr UINT kMask = LVIS_SELECTED | LVIS_FOCUSED;
  ListView_SetItemState(list, -1, 0, kMask);
  if (!index) return;
  ListView_SetItemState(list, static_cast<int>(*index), kMask, kMask);
  ListView_EnsureVisible(list, static_cast<int>(*index), FALSE);
}

}  // namespace vkey
