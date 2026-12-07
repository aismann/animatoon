// Renders the frames produced by the game thread and forwards keyboard / mouse input to it.
#pragma once

#include <array>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "axmol/axmol.h"
#include "pb/Platform.h"
#include "MobileController.h"
#include "ListMenuView.h"
#include "ShapeSpriteCache.h"

class MainScene : public ax::Scene
{
public:
    bool init() override;
    void update(float delta) override;
    ~MainScene() override;

private:
    struct FontCfg
    {
        const char* file;
        float size;
        float lineHeight;
    };

    void measureFonts();
    // filter = pb::SpriteFilter: 1 = the PNG as it is (old way), 2..4 = upscaled with xBRZ through ax::SpriteEx
    ax::Texture2D* loadSheetTexture(const std::string& relPath, bool keyBlackPixels = true, int filter = 1,
                                    int cellW = 0, int cellH = 0);
    ax::Texture2D* sheetTexture(int sheet);  // texture of a pb::Platform sheet (loaded on first use)
    void present(const std::vector<pb::Cmd>& cmds, uint32_t clearColor);
    ax::Sprite* nextSprite();
    ax::Label* nextLabel(int font);
    void animateCreatures();  // animated DrawNode monsters (pb::Cmd::Creature): baked sprite frame or live DrawNode
    void animateWebs();       // spider webs (pb::Cmd::Web): baked sprite frame or live DrawNode
    void refreshShapes();     // static vector shapes (pb::Cmd::Shape): swap in the baked sprite once it is ready
    float updateBakeScale();  // screen pixels per design unit; clears the baked pictures when it changed
    void applyDrawMode(int mode);  // pb::DrawMode from the settings / F2: resets the cache and the display sprites
    void setupController();
    void syncTextInput();  // shows / hides the ui::EditBox the game thread asked for (pb::Platform::textInputOpen)

    ax::Node* _layer = nullptr;
    ax::LayerColor* _background = nullptr;
    std::vector<pb::Cmd> _frame;  // last frame; swapped with the platform buffer, so its memory is reused
    std::vector<ax::Sprite*> _sprites;
    size_t _spriteUsed = 0;
    std::array<std::vector<ax::Label*>, pb::FONT_COUNT> _labels;
    std::array<size_t, pb::FONT_COUNT> _labelUsed{};
    std::vector<ax::Texture2D*> _textures;  // per sheet
    int _spriteFilter = -1;  // pb::SpriteFilter the _textures were loaded with (-1 = none yet)
    ax::Texture2D* _white = nullptr;
    // All DrawNode graphics are shown as sprites baked with DrawNodeToSprite (see ShapeSpriteCache.h); the
    // DrawNodes are only drawn live until the picture for the current frame is baked.
    ShapeSpriteCache _baked;
    float _bakeScale = 0;  // screen pixels per design unit the pictures were baked for
    int _drawMode    = -1;  // pb::DrawMode in use (-1 = not applied yet)
    ax::Label* _drawModeLabel = nullptr;  // "Draw mode: ..." shown briefly after a switch
    std::array<ax::DrawNode*, pb::SHAPE_COUNT> _shapes{};  // vector graphics for pb::Cmd::Shape (e.g. body outline)
    std::array<ax::Sprite*, pb::SHAPE_COUNT> _shapeSprites{};  // their baked pictures
    std::array<ax::Vec2, pb::SHAPE_COUNT> _shapeDrawSize{};    // size the shape was last presented with
    // animated DrawNode monsters (spider ...), pooled like the sprites; params of the last presented frame
    struct CreatureSlot
    {
        ax::DrawNode* node = nullptr;
        ax::Sprite* sprite = nullptr;  // baked frame (same position / rotation / z as node)
        int kind = 0, variant = 0;
        float w = 0, h = 0;            // drawn size in design units
        pb::CreaturePose pose = pb::CREATURE_IDLE;
        uint32_t poseStart = 0;
        float alpha = 1.f;
        bool mirror = false;           // side view monster walking left (monster editor models)
        bool live   = false;           // never baked (monster editor preview)
    };
    std::vector<CreatureSlot> _creatures;
    size_t _creatureUsed = 0;
    // spider webs (pb::Cmd::Web, see WebShape.h), pooled, redrawn every frame (breeze, dew)
    struct WebSlot
    {
        ax::DrawNode* node = nullptr;
        ax::Sprite* sprite = nullptr;  // baked frame
        uint32_t seed = 0;
        float sx = 1, sy = 1;          // design units per web unit
        int style = -1, tilesW = 1, tilesH = 1;
        int thickness = 1;             // threads 0 thin, 1 medium, 2 thick
        float alpha = 1.f;
    };
    std::vector<WebSlot> _webs;
    size_t _webUsed = 0;
    ListMenuView* _listMenu = nullptr;  // scrollable menu lists (ui::ListView), e.g. Eigenschaften
    ax::ui::EditBox* _edit  = nullptr;  // text input of the level editor (native keyboard on Android)
    pb::TextInputState _textIn;
    bool _editOpenKeyboard = false;      // open the keyboard one frame after the box was added
    int _z = 0;
    int _musicId = -1;  // AudioEngine id of the looping background music, -1 = none
    bool _started = false;
    bool _altDown = false;

    ax::EventListenerKeyboard* _keyboard = nullptr;
    ax::PointerEventListener* _pointer = nullptr;

    // on-screen controller (shown on Android/iOS, hidden on desktop): drives the same
    // pb::Platform::onKey() calls as the keyboard does on Windows
    MobileController* _pad = nullptr;
    ax::Node* _padLabels   = nullptr;
    bool _padDir[4]        = {false, false, false, false};  // Up, Down, Left, Right as last sent
    std::unordered_set<intptr_t> _gamePointers;            // pointers whose down went to the game
    std::unordered_map<intptr_t, ax::Vec2> _pointerPos;     // their last position (pinch)
    float _pinchDist = 0.f;                                 // distance of the two pinch fingers, 0 = start again
    void pinchMoved();
    // map zoom (pb::Cmd::MapZoom groups): map commands get z below kUiZBand, the rest above it
    static constexpr int kUiZBand = 1 << 20;
    bool _inMap = false, _mapZoomUsed = false;
    float _mapZoomNow = 1.f;
    ax::DrawNode* _mapMask = nullptr;
    int nextZ();
    const pb::Cmd& zoomCmd(const pb::Cmd& c, pb::Cmd& out) const;
    // keyboard feedback: keys held on the physical keyboard light up the matching controller button
    struct KeyMark
    {
        ax::Vec2 center;
        float radius = 0;    // > 0: round button
        ax::Rect rect;       // radius == 0: d-pad arrow
    };
    std::unordered_map<int, KeyMark> _keyMarks;  // pb key -> where it sits on the controller
    std::unordered_set<int> _kbDown;             // pb keys currently held on the keyboard
    ax::DrawNode* _kbHighlight = nullptr;
    void redrawKeyboardHighlight();
};
