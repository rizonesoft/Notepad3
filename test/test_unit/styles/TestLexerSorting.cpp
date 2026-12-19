#include "Styles.h"
#include "StylesFakes.h"
#include <catch_amalgamated.hpp>
#include <commctrl.h>
#include <string>
#include <vector>

namespace {

std::wstring DisplayName(PEDITLEXER lexer)
{
    WCHAR name[MIDSZ_BUFFER] = L"";
    Style_GetLexerDisplayName(lexer, name, COUNTOF(name));
    return name;
}

struct LexerViews {
    LexerViews()
    {
        ResetStylesFakes();
        INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_TREEVIEW_CLASSES | ICC_LISTVIEW_CLASSES };
        REQUIRE(InitCommonControlsEx(&controls));
        parent = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
        tree = CreateWindowExW(0, WC_TREEVIEWW, L"", WS_CHILD, 0, 0, 100, 100, parent, nullptr, nullptr, nullptr);
        list = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT, 0, 0, 100, 100, parent, nullptr, nullptr, nullptr);
        REQUIRE(tree);
        REQUIRE(list);
    }
    ~LexerViews() { DestroyWindow(parent); }
    HWND parent = nullptr;
    HWND tree = nullptr;
    HWND list = nullptr;
};

}

TEST_CASE_METHOD(LexerViews, "The lexer dialogs sort by display name below the pinned defaults", "[styles]")
{
    std::vector<PEDITLEXER> const registry(g_pLexArray, g_pLexArray + Style_NumOfLexers());
    for (PEDITLEXER lexer : registry) {
        std::wstring name = DisplayName(lexer);
        TVINSERTSTRUCT root = {};
        root.hInsertAfter = TVI_LAST;
        root.item.mask = TVIF_PARAM | TVIF_TEXT;
        root.item.lParam = reinterpret_cast<LPARAM>(lexer);
        root.item.pszText = name.data();
        HTREEITEM const node = TreeView_InsertItem(tree, &root);
        for (LPCWSTR style : { L"Zulu style", L"Alpha style" }) {
            TVINSERTSTRUCT child = {};
            child.hParent = node;
            child.hInsertAfter = TVI_LAST;
            child.item.mask = TVIF_TEXT;
            child.item.pszText = const_cast<LPWSTR>(style);
            TreeView_InsertItem(tree, &child);
        }
        LVITEM item = {};
        item.mask = LVIF_PARAM | LVIF_TEXT;
        item.iItem = ListView_GetItemCount(list);
        item.lParam = reinterpret_cast<LPARAM>(lexer);
        item.pszText = name.data();
        ListView_InsertItem(list, &item);
    }
    int const apdlIndex = _GetLexerIndex(&lexAPDL);
    HTREEITEM const current = _FindLexerTreeItem(tree, &lexAPDL);
    TreeView_SelectItem(tree, current);

    TV_SORTCB sort = { nullptr, _CompareLexersByDisplayName, 0 };
    CHECK(TreeView_SortChildrenCB(tree, &sort, FALSE));
    CHECK(ListView_SortItems(list, _CompareLexersByDisplayName, 0));

    std::vector<PEDITLEXER> sorted;
    for (HTREEITEM node = TreeView_GetRoot(tree); node; node = TreeView_GetNextSibling(tree, node)) {
        TVITEM item = {};
        item.mask = TVIF_PARAM;
        item.hItem = node;
        TreeView_GetItem(tree, &item);
        sorted.push_back(reinterpret_cast<PEDITLEXER>(item.lParam));
        WCHAR styleName[MIDSZ_BUFFER] = L"";
        TVITEM child = {};
        child.mask = TVIF_TEXT;
        child.hItem = TreeView_GetChild(tree, node);
        child.pszText = styleName;
        child.cchTextMax = COUNTOF(styleName);
        TreeView_GetItem(tree, &child);
        // Style children keep their order.
        CHECK(std::wstring(styleName) == L"Zulu style");
    }
    REQUIRE(sorted.size() == registry.size());
    for (size_t i = 0; i < 3; ++i) {
        CHECK(sorted[i] == registry[i]);
    }
    // A translated name sorts by its translation, and equal names by registration (StylesStrings.rc).
    bool const yamlFirst = _GetLexerIndex(&lexYAML) < _GetLexerIndex(&lexTOML);
    CHECK(sorted[3] == (yamlFirst ? &lexYAML : &lexTOML));
    CHECK(sorted[4] == (yamlFirst ? &lexTOML : &lexYAML));
    for (size_t i = 3; i + 1 < sorted.size(); ++i) {
        CAPTURE(DisplayName(sorted[i]), DisplayName(sorted[i + 1]));
        CHECK(StrCompareLinguistic(DisplayName(sorted[i]).c_str(), DisplayName(sorted[i + 1]).c_str(), NORM_IGNORECASE) <= 0);
    }
    for (size_t i = 0; i < sorted.size(); ++i) {
        CHECK(_GetListViewLexer(list, static_cast<int>(i)) == sorted[i]);
    }

    CHECK(TreeView_GetSelection(tree) == current);
    CHECK(_FindLexerTreeItem(tree, &lexAPDL) == current);
    CHECK(_FindLexerTreeItem(tree, nullptr) == nullptr);
    CHECK(_GetListViewLexer(list, -1) == nullptr);
    // Sorting reorders the views, not the registry.
    CHECK(_GetLexerIndex(&lexAPDL) == apdlIndex);
    CHECK(std::vector<PEDITLEXER>(g_pLexArray, g_pLexArray + Style_NumOfLexers()) == registry);
}
