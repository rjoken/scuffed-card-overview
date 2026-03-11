#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/textdlg.h>
#include <wx/mstream.h>
#include <vector>
#include <unordered_map>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include "app_icon.h"

struct CardSlot
{
    int imageId = -1;
    int count = 0;
};

class CardGridPanel : public wxPanel
{
public:
    CardGridPanel(wxWindow *parent) : wxPanel(parent)
    {
        SetBackgroundStyle(wxBG_STYLE_PAINT);

        Bind(wxEVT_PAINT, &CardGridPanel::OnPaint, this);
        Bind(wxEVT_LEFT_DCLICK, &CardGridPanel::OnLeftDClick, this);
        Bind(wxEVT_MOUSEWHEEL, &CardGridPanel::OnMouseWheel, this);
        Bind(wxEVT_SIZE, &CardGridPanel::OnSize, this);

        LoadImages();
        LoadState();

        if (slots.empty())
        {
            slots.resize(64);
        }
    }

    ~CardGridPanel() override
    {
        SaveState();
    }

private:
    static constexpr int TILE_W = 102;
    static constexpr int TILE_H = 96;
    static constexpr int PADDING = 0;
    static constexpr int MAX_IMAGE_ID = 723;

    std::vector<CardSlot> slots;
    std::unordered_map<int, wxBitmap> bitmaps;

    int GetColumns() const
    {
        int w, h;
        GetClientSize(&w, &h);
        int cellW = TILE_W + PADDING;

        return std::max(1, w / cellW);
    }

    wxRect GetTileRect(int index) const
    {
        int cols = GetColumns();
        int col = index % cols;
        int row = index / cols;
        int x = col * (TILE_W + PADDING);
        int y = row * (TILE_H + PADDING);
        return wxRect(x, y, TILE_W, TILE_H);
    }

    int HitTest(const wxPoint &pt) const
    {
        for (int i = 0; i < static_cast<int>(slots.size()); ++i)
        {
            if (GetTileRect(i).Contains(pt))
            {
                return i;
            }
        }
        return -1;
    }

    void OnSize(wxSizeEvent &event)
    {
        Refresh();
        event.Skip();
    }

    void OnPaint(wxPaintEvent &event)
    {
        wxAutoBufferedPaintDC dc(this);
        dc.Clear();

        wxRect clientRect(wxPoint(0, 0), GetClientSize());

        for (int i = 0; i < static_cast<int>(slots.size()); ++i)
        {
            wxRect rect = GetTileRect(i);

            if (!clientRect.Contains(rect))
            {
                continue; // only draw if fully inside window
            }

            const auto &slot = slots[i];
            if (slot.imageId >= 0)
            {
                auto it = bitmaps.find(slot.imageId);
                if (it != bitmaps.end())
                {
                    dc.DrawBitmap(it->second, rect.x, rect.y, false);
                }
                else
                {
                    dc.SetBrush(*wxRED_BRUSH);
                    dc.DrawRectangle(rect);
                    dc.DrawText("Missing", rect.x + 20, rect.y + 50);
                }

                wxString countText = wxString::Format("%d", slot.count);

                wxFont countFont = dc.GetFont();
                countFont.SetPointSize(countFont.GetPointSize() * 2);
                dc.SetFont(countFont);

                wxSize textSize = dc.GetTextExtent(countText);
                const int badgePad = 3;

                wxRect badge(rect.x + rect.width - (textSize.x + badgePad * 2), rect.y + rect.height - (textSize.y + badgePad * 2), textSize.x + badgePad * 2, textSize.y + badgePad * 2);

                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(wxColour(0, 0, 0, 200)));
                dc.DrawRectangle(badge);

                dc.SetTextForeground(*wxWHITE);
                dc.DrawText(countText, badge.x + badgePad, badge.y + badgePad);
                dc.SetTextForeground(GetForegroundColour());

                dc.SetFont(GetFont());
            }
            else
            {
                dc.SetBrush(*wxGREEN_BRUSH);
                dc.DrawRectangle(rect);
            }
        }
    }

    void OnMouseWheel(wxMouseEvent &event)
    {
        int index = HitTest(event.GetPosition());
        if (index < 0)
            return;

        auto &slot = slots[index];
        if (slot.imageId < 1)
            return;

        int rotation = event.GetWheelRotation();
        if (rotation > 0)
        {
            slot.count++;
        }
        else if (rotation < 0)
        {
            slot.count = std::max(0, slot.count - 1);
        }

        Refresh();
    }

    void OnLeftDClick(wxMouseEvent &event)
    {
        int index = HitTest(event.GetPosition());
        if (index < 0)
            return;

        wxTextEntryDialog dialog(this, "Enter image ID (or -1 to clear):", "Set Image");
        if (dialog.ShowModal() != wxID_OK)
        {
            return;
        }

        long value = 0;
        if (!dialog.GetValue().ToLong(&value))
        {
            wxMessageBox("Invalid number.");
            return;
        }

        auto &slot = slots[index];

        if (value < 1)
        {
            slot.imageId = -1;
            slot.count = 0;
        }
        else if (value <= MAX_IMAGE_ID)
        {
            slot.imageId = static_cast<int>(value);
        }
        else
        {
            wxMessageBox("Image ID out of range.");
            return;
        }

        Refresh();
    }

    void LoadImages()
    {

        for (int i = 1; i < MAX_IMAGE_ID; ++i)
        {
            std::filesystem::path path = std::filesystem::path("images") / (std::to_string(i) + ".png");
            if (std::filesystem::exists(path))
            {

                wxBitmap bmp(path.string(), wxBITMAP_TYPE_PNG);
                if (bmp.IsOk())
                {
                    if (bmp.GetWidth() != TILE_W || bmp.GetHeight() != TILE_H)
                    {
                        wxImage img = bmp.ConvertToImage();
                        if (img.IsOk())
                        {
                            img = img.Scale(TILE_W, TILE_H, wxIMAGE_QUALITY_HIGH);
                            bmp = wxBitmap(img);
                        }
                    }

                    bitmaps.emplace(i, bmp);
                }
            }
        }
    }

    void SaveState()
    {
        nlohmann::json j = nlohmann::json::array();
        for (const auto &slot : slots)
        {
            j.push_back({{"imageId", slot.imageId},
                         {"count", slot.count}});
        }

        std::ofstream out("settings.json");
        out << j.dump(2);
    }

    void LoadState()
    {
        if (!std::filesystem::exists("settings.json"))
            return;

        std::ifstream in("settings.json");
        nlohmann::json j;
        in >> j;

        slots.clear();
        for (const auto &item : j)
        {
            CardSlot slot;
            slot.imageId = item.value("imageId", -1);
            slot.count = item.value("count", 0);
            slots.push_back(slot);
        }
    }
};

class MainFrame : public wxFrame
{
public:
    MainFrame() : wxFrame(nullptr, wxID_ANY, "CARD HIPPOVERVIEW 0.1 ALPHA!!!!", wxDefaultPosition, wxSize(900, 700))
    {
        wxMemoryInputStream is(frankerz_png, frankerz_png_len);
        wxImage icon(is, wxBITMAP_TYPE_PNG);
        if (icon.IsOk())
        {
            wxBitmap bmp(icon);
            wxIcon icon;
            icon.CopyFromBitmap(bmp);
            SetIcon(icon);
        }
        new CardGridPanel(this);
    }
};

class CardOverviewApp : public wxApp
{
public:
    bool OnInit() override
    {
        wxImage::AddHandler(new wxPNGHandler());

        auto *frame = new MainFrame();
        frame->Show();
        return true;
    }
};

wxIMPLEMENT_APP(CardOverviewApp);