// Trooper Toolbox paints its main page's slot frames into its background texture (customization_menu_bg.tga; the slot
// boxes themselves are frameless translucent fills). So the slots ttmerge.cpp brings over from the second page sit
// where the art has none. While merged, every slot gets a frame of its own, as its child, drawn over whatever the
// background has there: a hidden slot takes our frame with it (TT's baked-in frame under it stays).
//
// A frame is a clone of a template with four bars (gui/tt_frames.xml), stretched to the slot's drawn box; the merged
// slots are framed after ttmerge.cpp resized them, and SupportGear2/3's moves (Arrange) carry their frames along.
//
// Empty boxes, merged or not: a slot slots.cpp hides (nothing for this trooper) would leave TT's baked-in frame empty
// on screen, so while it's hidden a faint copy of the stock slot fill (gui/tt_frames.xml) sits in that frame, unclickable
// (a StaticImage): it reads as an unused slot. Nothing opaque can hide a baked frame instead: TT draws its background
// translucent over a blurred backdrop, and flat covers showed as blocks. A box is a sibling just before the slots in
// the slot's parent (over the background, under every slot), placed on the slot's centre each time it's shown.
// Second-page slots have their baked frames on TT's second background, so theirs only show while not merged.
#include "slots/ttframes.h"

#include <cstring>
#include <vector>

#include "core/game.h"
#include "core/gui.h"
#include "slots/slots.h"
#include "slots/ttmerge.h"

namespace {

constexpr const char* kFrame = "#dk2ml_tt_frame";
constexpr const char* kFrameDark = "#dk2ml_tt_frame_dark";
constexpr const char* kBars[] = {"#dk2ml_tt_frame_t", "#dk2ml_tt_frame_b", "#dk2ml_tt_frame_l", "#dk2ml_tt_frame_r"};

// the slots TT frames on its main page, then the merged ones
constexpr const char* kFramed[] = {"PrimaryWeapon", "SecondaryWeapon", "Helmet", "Armor", "UtilityPouch1",
                                   "UtilityPouch2", "SupportGear1", "Custom1", "Custom2", "Custom3", "Custom4",
                                   "Custom5", "Custom6", "Custom7", "Custom8", "Custom9", "SupportGear2", "SupportGear3"};
constexpr size_t kCount = sizeof(kFramed) / sizeof(kFramed[0]);
constexpr const char* kDark = "Armor"; // on the figure's cream plate carrier

constexpr float kThick = 4;  // bar thickness
constexpr float kMargin = 4; // the slot textures' transparent border, in texture pixels

void* g_frames[kCount] = {};
bool g_ready = false;  // set up for this GUI
bool g_failed = false; // couldn't be, for this GUI (logged once)

// the slots with a frame baked into TT's backgrounds: the main page's, then the second page's
struct Painted {
    const char* name;
    bool secondPage;
};
constexpr const char* kEmpty = "#dk2ml_tt_empty";
constexpr Painted kPainted[] = {
    {"PrimaryWeapon", false}, {"SecondaryWeapon", false}, {"Helmet", false},  {"Armor", false},
    {"UtilityPouch1", false}, {"UtilityPouch2", false},   {"SupportGear1", false}, {"Custom1", false},
    {"Custom2", false},       {"Custom3", false},         {"Custom4", false},  {"Custom5", false},
    {"Custom6", false},       {"Custom7", true},          {"Custom8", true},   {"Custom9", true},
    {"SupportGear2", true},   {"SupportGear3", true}};
constexpr size_t kPaintedCount = sizeof(kPainted) / sizeof(kPainted[0]);

void* g_emptySlots[kPaintedCount] = {};
void* g_empties[kPaintedCount] = {};
bool g_emptiesTried = false; // set up (or found nothing to do) for this GUI

// A slot's box as drawn: its unchecked Button's normal render object, size x scale, less the texture's border.
bool Box(void* checkbox, float& w, float& h)
{
    void* button = dk2ml::At<void*>(checkbox, game::GUI_Checkbox_m_pButtons.Offset());
    if (!button)
        return false;
    char* render = &dk2ml::At<char>(button, game::GUI_Button_m_renderObjects.Offset());
    const float* size = &dk2ml::At<float>(render, game::RenderObject2D_size.Offset());
    const float* scale = &dk2ml::At<float>(render, game::RenderObject2D_scale.Offset());
    w = (size[0] - 2 * kMargin) * scale[0];
    h = (size[1] - 2 * kMargin) * scale[1];
    return w > 2 * kThick && h > 2 * kThick;
}

// The four bars along the inside of a w x h box centered on the frame (+y up).
void Shape(void* frame, float w, float h)
{
    void* bars[4];
    for (int i = 0; i < 4; i++)
        bars[i] = gui::Find(frame, kBars[i]);
    gui::StretchTo(bars[0], w, kThick);
    gui::SetOrigin(bars[0], 0, (h - kThick) / 2);
    gui::StretchTo(bars[1], w, kThick);
    gui::SetOrigin(bars[1], 0, -(h - kThick) / 2);
    gui::StretchTo(bars[2], kThick, h);
    gui::SetOrigin(bars[2], -(w - kThick) / 2, 0);
    gui::StretchTo(bars[3], kThick, h);
    gui::SetOrigin(bars[3], (w - kThick) / 2, 0);
}

// what the game does for its own cloned list items (as cards.cpp does): re-resolve action targets, drop the name
void* Clone(void* tmpl)
{
    void* clone = game::GUI_StaticImage_CloneInternal(tmpl);
    if (!clone)
        return nullptr;
    game::GUI_Item_UpdatePointerReferences(clone, clone, game::GuiRoot());
    game::GUI_Item_SetName(clone, nullptr);
    return clone;
}

// The slot's full drawn box, texture border included (the frames' Box less the border).
bool FullBox(void* checkbox, float& w, float& h)
{
    if (!Box(checkbox, w, h))
        return false;
    char* render = &dk2ml::At<char>(dk2ml::At<void*>(checkbox, game::GUI_Checkbox_m_pButtons.Offset()), game::GUI_Button_m_renderObjects.Offset());
    const float* scale = &dk2ml::At<float>(render, game::RenderObject2D_scale.Offset());
    w += 2 * kMargin * scale[0];
    h += 2 * kMargin * scale[1];
    return true;
}

bool Fail(const char* why)
{
    if (!g_failed)
        game::api->Log("ttframes: %s; no slot frames", why);
    g_failed = true;
    return false;
}

bool Setup(void* inventory)
{
    if (!game::GUI_StaticImage_CloneInternal.Resolved())
        return Fail("no StaticImage::CloneInternal");
    if (!inventory)
        return Fail("TT's #inventory_panel not found");
    void* root = game::GuiRoot();
    void* light = gui::Find(root, kFrame);
    void* dark = gui::Find(root, kFrameDark);
    if (!gui::IsA(light, game::GUI_StaticImage_vftable.Address()) || !gui::IsA(dark, game::GUI_StaticImage_vftable.Address()))
        return Fail("gui/tt_frames.xml's items not found");

    int framed = 0;
    for (size_t i = 0; i < kCount; i++) {
        void* slot = gui::Find(inventory, kFramed[i]);
        float w, h;
        if (!gui::IsA(slot, game::GUI_Checkbox_vftable.Address()) || !Box(slot, w, h))
            continue;
        void* frame = Clone(strcmp(kFramed[i], kDark) == 0 ? dark : light);
        if (!frame)
            continue;
        gui::AddChild(slot, frame); // last: drawn over the box's fill
        gui::SetOrigin(frame, 0, 0);
        Shape(frame, w, h);
        g_frames[i] = frame;
        framed++;
    }
    if (framed == 0)
        return Fail("no slot to frame");
    game::api->Log("ttframes: %d slots framed", framed);
    return true;
}

// Clones an empty box per painted slot into the slot's parent, before the first such slot there (that slot and its
// later siblings re-added after the boxes, in order, as loadouts' PlacePanel does). Once per GUI; quiet without TT.
void SetupEmpties()
{
    void* gameGUI = game::GameGUI();
    void* screen = gameGUI ? dk2ml::At<void*>(gameGUI, game::GameGUI_m_pCustomizationScreen.Offset()) : nullptr;
    if (!screen)
        return; // try again next time
    g_emptiesTried = true;
    if (!gui::Find(screen, "#cosmetic_panel"))
        return; // no Trooper Toolbox
    if (!game::GUI_StaticImage_CloneInternal.Resolved()) {
        game::api->Log("ttframes: no StaticImage::CloneInternal; hidden slots leave TT's frames empty");
        return;
    }
    const void* imageVtbl = game::GUI_StaticImage_vftable.Address();
    void* root = game::GuiRoot();
    std::vector<void*> parents;
    int made = 0;
    for (size_t i = 0; i < kPaintedCount; i++) {
        void* slot = gui::Find(screen, kPainted[i].name);
        void* tmpl = gui::Find(root, kEmpty);
        if (!gui::IsA(slot, game::GUI_Checkbox_vftable.Address()) || !gui::IsA(tmpl, imageVtbl))
            continue;
        void* box = Clone(tmpl);
        if (!box)
            continue;
        gui::ShowIf(box, false);
        g_emptySlots[i] = slot;
        g_empties[i] = box;
        made++;
        void* parent = gui::Parent(slot);
        bool known = false;
        for (void* p : parents)
            known |= p == parent;
        if (!known)
            parents.push_back(parent);
    }
    if (made == 0) {
        game::api->Log("ttframes: gui/tt_frames.xml's empty box or TT's slots not found; hidden slots leave TT's frames empty");
        return;
    }
    for (void* parent : parents) {
        bool moving = false;
        for (void* c : gui::Children(parent)) {
            if (!moving) {
                for (void* slot : g_emptySlots)
                    moving |= slot == c;
                if (moving)
                    for (size_t i = 0; i < kPaintedCount; i++)
                        if (g_empties[i] && gui::Parent(g_emptySlots[i]) == parent)
                            gui::AddChild(parent, g_empties[i]);
            }
            if (moving)
                gui::AddChild(parent, c);
        }
    }
    game::api->Log("ttframes: %d empty boxes for painted slot frames", made);
}

// The box on the slot's spot: same size and alignment, so the same centre, stretched to the slot's drawn box.
void PlaceEmpty(void* box, void* slot)
{
    float w, h;
    if (!FullBox(slot, w, h))
        return;
    int* size = &dk2ml::At<int>(box, game::GUI_Item_m_size.Offset());
    const int* slotSize = &dk2ml::At<int>(slot, game::GUI_Item_m_size.Offset());
    size[0] = slotSize[0];
    size[1] = slotSize[1];
    unsigned flags = dk2ml::At<unsigned>(slot, game::GUI_Item_m_alignFlags.Offset());
    dk2ml::At<unsigned>(box, game::GUI_Item_m_alignFlags.Offset()) = flags;
    const float* origin = &dk2ml::At<float>(slot, flags ? game::GUI_Item_m_alignOffset.Offset() : game::GUI_Item_m_localOrigin.Offset());
    gui::SetOrigin(box, origin[0], origin[1]);
    gui::StretchTo(box, w, h);
}

} // namespace

void TtFrames_UpdateEmpty()
{
    if (!g_emptiesTried)
        SetupEmpties();
    bool merged = TtMerge_IsMerged();
    for (size_t i = 0; i < kPaintedCount; i++) {
        if (!g_empties[i])
            continue;
        bool show = Slots_IsSuppressed(g_emptySlots[i]) && !(kPainted[i].secondPage && merged);
        if (show)
            PlaceEmpty(g_empties[i], g_emptySlots[i]);
        gui::ShowIf(g_empties[i], show);
    }
}

void TtFrames_Apply(void* inventory)
{
    if (!g_ready) {
        if (g_failed || !Setup(inventory))
            return;
        g_ready = true;
    }
    for (void* frame : g_frames)
        gui::ShowIf(frame, true);
}

void TtFrames_Remove()
{
    if (!g_ready)
        return;
    for (void* frame : g_frames)
        gui::ShowIf(frame, false);
}

void TtFrames_OnGuiLoaded()
{
    for (void*& frame : g_frames)
        frame = nullptr;
    g_ready = g_failed = false;
    for (size_t i = 0; i < kPaintedCount; i++)
        g_emptySlots[i] = g_empties[i] = nullptr;
    g_emptiesTried = false;
}
