
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

using namespace geode::prelude;

enum class WaveSize {
    Big,
    Mini
};

enum class WaveSpeed {
    Speed05,
    Speed1x,
    Speed2x,
    Speed3x,
    Speed4x
};

// ============================================================
// NUMBER UTILITIES
// ============================================================

namespace NumberUtils {

    inline std::string format(double value) {
        if (!std::isfinite(value)) {
            return "Invalid";
        }

        return fmt::format("{:.17g}", value);
    }

    inline bool parseDouble(
        std::string const& input,
        double& output
    ) {
        if (input.empty()) {
            return false;
        }

        errno = 0;

        char* end = nullptr;

        double value = std::strtod(
            input.c_str(),
            &end
        );

        if (
            end == input.c_str() ||
            end != input.c_str() + input.size() ||
            errno == ERANGE ||
            !std::isfinite(value) ||
            value <= 0.0
        ) {
            return false;
        }

        output = value;
        return true;
    }

    inline bool nearlyEqual(double a, double b) {
        return a == b;
    }

}

// ============================================================
// WAVE GAP CALCULATOR
// ============================================================

class WaveGapCalculator {
public:

    static double getWaveVertical(
        WaveSize size,
        WaveSpeed speed
    ) {
        if (size == WaveSize::Big) {
            switch (speed) {
                case WaveSpeed::Speed05:
                    return 251.159;

                case WaveSpeed::Speed1x:
                    return 311.580;

                case WaveSpeed::Speed2x:
                    return 387.421;

                case WaveSpeed::Speed3x:
                    return 468.001;

                case WaveSpeed::Speed4x:
                    return 576.000;
            }
        }
        else {
            switch (speed) {
                case WaveSpeed::Speed05:
                    return 502.321;

                case WaveSpeed::Speed1x:
                    return 623.162;

                case WaveSpeed::Speed2x:
                    return 774.843;

                case WaveSpeed::Speed3x:
                    return 936.004;

                case WaveSpeed::Speed4x:
                    return 1152.006;
            }
        }

        return 311.580;
    }

    static double calculateGap(
        WaveSize size,
        WaveSpeed speed,
        double tps,
        bool recommended
    ) {
        if (
            !std::isfinite(tps) ||
            tps <= 0.0
        ) {
            return std::numeric_limits<double>::quiet_NaN();
        }

        constexpr double MINIMUM_GAP = 3.0;

        const double vertical =
            getWaveVertical(size, speed);

        const double multiplier =
            recommended ? 2.0 : 1.0;

        const double delta =
            (vertical * multiplier) / tps;

        return MINIMUM_GAP + delta;
    }

    static std::string getPrecisionStatus(
        double requested,
        double actual
    ) {
        if (
            !std::isfinite(requested) ||
            !std::isfinite(actual)
        ) {
            return "Invalid precision";
        }

        if (requested <= 3.0) {
            return "g <= 3 | Double precision limit";
        }

        if (requested == actual) {
            return "No coordinate rounding";
        }

        const double error =
            actual - requested;

        const double absoluteError =
            std::abs(error);

        return fmt::format(
            "Rounding: {} -> {} units | Error: {}",
            NumberUtils::format(requested),
            NumberUtils::format(actual),
            NumberUtils::format(error)
        );
    }

};

// ============================================================
// PLACEMENT INFORMATION
// ============================================================

struct GapPlacement {
    CCPoint bottomPosition;
    CCPoint topPosition;

    double requestedGap = 0.0;
    double actualGap = 0.0;
    double roundingError = 0.0;

    bool valid = false;
};

class WaveGapPopup : public Popup {

protected:

    static constexpr const char* BG_ON =
        "GJ_button_01.png";

    static constexpr const char* BG_OFF =
        "GJ_button_02.png";

    static constexpr const char* BG_SPEED_OFF =
        "GJ_button_04.png";

    TextInput* m_tpsInput = nullptr;

    CCLabelBMFont* m_resultLabel = nullptr;
    CCLabelBMFont* m_roundingLabel = nullptr;

    CCMenuItemSpriteExtra* m_bigBtn = nullptr;
    CCMenuItemSpriteExtra* m_miniBtn = nullptr;
    CCMenuItemSpriteExtra* m_smallestBtn = nullptr;
    CCMenuItemSpriteExtra* m_recBtn = nullptr;

    std::array<
        CCMenuItemSpriteExtra*,
        5
    > m_speedBtns{};

    WaveSize m_selectedSize =
        WaveSize::Big;

    WaveSpeed m_selectedSpeed =
        WaveSpeed::Speed1x;

    bool m_isRecommended = false;

    static constexpr std::array<
        WaveSpeed,
        5
    > m_speedValues = {
        WaveSpeed::Speed05,
        WaveSpeed::Speed1x,
        WaveSpeed::Speed2x,
        WaveSpeed::Speed3x,
        WaveSpeed::Speed4x
    };

    static constexpr std::array<
        const char*,
        5
    > m_speedNames = {
        "0.5x",
        "1x",
        "2x",
        "3x",
        "4x"
    };

    // --------------------------------------------------------
    // UI HELPERS
    // --------------------------------------------------------

    CCMenuItemSpriteExtra* makeButton(
        char const* text,
        int width,
        char const* bg,
        float textScale,
        SEL_MenuHandler callback
    ) {
        auto sprite = ButtonSprite::create(
            text,
            width,
            true,
            "goldFont.fnt",
            bg,
            30.f,
            textScale
        );

        return CCMenuItemSpriteExtra::create(
            sprite,
            this,
            callback
        );
    }

    void layoutRow(
        std::vector<CCMenuItemSpriteExtra*> const& buttons,
        std::vector<float> const& widths,
        float y,
        float gap
    ) {
        if (
            buttons.empty() ||
            buttons.size() != widths.size()
        ) {
            return;
        }

        float total =
            gap * static_cast<float>(buttons.size() - 1);

        for (float width : widths) {
            total += width;
        }

        float x = -total / 2.f;

        for (size_t i = 0; i < buttons.size(); ++i) {
            m_buttonMenu->addChildAtPosition(
                buttons[i],
                Anchor::Center,
                {
                    x + widths[i] / 2.f,
                    y
                }
            );

            x += widths[i] + gap;
        }
    }

    static void setBtnBG(
        CCMenuItemSpriteExtra* button,
        char const* bg
    ) {
        if (!button) {
            return;
        }

        if (
            auto sprite = typeinfo_cast<ButtonSprite*>(
                button->getNormalImage()
            )
        ) {
            sprite->updateBGImage(bg);
        }
    }

    // --------------------------------------------------------
    // TPS INPUT
    // --------------------------------------------------------

    bool getTPS(double& output) const {
        if (!m_tpsInput) {
            return false;
        }

        return NumberUtils::parseDouble(
            m_tpsInput->getString(),
            output
        );
    }

    // --------------------------------------------------------
    // PLACEMENT CALCULATION
    // --------------------------------------------------------

    GapPlacement calculatePlacement(
        double requestedGap
    ) const {
        GapPlacement result;

        result.requestedGap = requestedGap;

        if (
            !std::isfinite(requestedGap) ||
            requestedGap <= 0.0
        ) {
            return result;
        }

        auto editor = LevelEditorLayer::get();

        if (
            !editor ||
            !editor->m_objectLayer
        ) {
            return result;
        }

        auto winSize =
            CCDirector::sharedDirector()->getWinSize();

        CCPoint worldPosition =
            editor->m_objectLayer->convertToNodeSpace(
                winSize / 2.f
            );

        const float centerX =
            std::floor(worldPosition.x / 30.f) * 30.f + 15.f;

        const float centerY =
            std::floor(worldPosition.y / 30.f) * 30.f + 15.f;

        result.bottomPosition = {
            centerX,
            centerY - 15.f
        };

        // Calculate in double first.
        const double exactTopY =
            static_cast<double>(
                result.bottomPosition.y
            ) + 30.0 + requestedGap;

        // Geometry Dash object positions use float.
        result.topPosition = {
            centerX,
            static_cast<float>(exactTopY)
        };

        // Calculate the actual representable gap.
        result.actualGap =
            static_cast<double>(
                result.topPosition.y
            ) -
            static_cast<double>(
                result.bottomPosition.y
            ) -
            30.0;

        result.roundingError =
            result.actualGap - requestedGap;

        result.valid =
            std::isfinite(result.actualGap);

        return result;
    }

    // --------------------------------------------------------
    // DISPLAY
    // --------------------------------------------------------

    void recalculateAndDisplay() {

        double tps = 0.0;

        if (!getTPS(tps)) {
            if (m_resultLabel) {
                m_resultLabel->setString(
                    "Invalid TPS"
                );
            }

            if (m_roundingLabel) {
                m_roundingLabel->setString(
                    "Enter a valid positive number"
                );
            }

            return;
        }

        const double gap =
            WaveGapCalculator::calculateGap(
                m_selectedSize,
                m_selectedSpeed,
                tps,
                m_isRecommended
            );

        if (!std::isfinite(gap)) {
            if (m_resultLabel) {
                m_resultLabel->setString(
                    "Gap overflow"
                );
            }

            if (m_roundingLabel) {
                m_roundingLabel->setString(
                    "Cannot represent this result"
                );
            }

            return;
        }

        const std::string mode =
            m_isRecommended
                ? "Recommended Gap"
                : "Smallest Gap";

        if (m_resultLabel) {
            m_resultLabel->setString(
                fmt::format(
                    "{}: {} units",
                    mode,
                    NumberUtils::format(gap)
                ).c_str()
            );

            m_resultLabel->limitLabelWidth(
                310.f,
                0.42f,
                0.14f
            );
        }

        if (m_roundingLabel) {

            std::string status;

            if (gap <= 3.0) {
                status =
                    "g <= 3 | Double precision limit";
            }
            else {
                auto placement =
                    calculatePlacement(gap);

                if (!placement.valid) {
                    status =
                        "Placement preview unavailable";
                }
                else if (
                    placement.actualGap == gap
                ) {
                    status =
                        "No coordinate rounding";
                }
                else {
                    status = fmt::format(
                        "Rounding: {} -> {} | Error: {}",
                        NumberUtils::format(gap),
                        NumberUtils::format(
                            placement.actualGap
                        ),
                        NumberUtils::format(
                            placement.roundingError
                        )
                    );
                }
            }

            m_roundingLabel->setString(
                status.c_str()
            );

            m_roundingLabel->limitLabelWidth(
                310.f,
                0.55f,
                0.25f
            );
        }
    }

    // --------------------------------------------------------
    // BUTTON CALLBACKS
    // --------------------------------------------------------

    void onSelectSizeBig(CCObject*) {
        m_selectedSize = WaveSize::Big;

        updateVisuals();
        recalculateAndDisplay();
    }

    void onSelectSizeMini(CCObject*) {
        m_selectedSize = WaveSize::Mini;

        updateVisuals();
        recalculateAndDisplay();
    }

    void onSelectSpeed(CCObject* sender) {

        auto button =
            static_cast<CCNode*>(sender);

        int index =
            button ? button->getTag() : -1;

        if (index < 0 || index >= 5) {
            return;
        }

        m_selectedSpeed =
            m_speedValues[index];

        updateVisuals();
        recalculateAndDisplay();
    }

    void onSelectSmallest(CCObject*) {
        m_isRecommended = false;

        updateVisuals();
        recalculateAndDisplay();
    }

    void onSelectRecommended(CCObject*) {
        m_isRecommended = true;

        updateVisuals();
        recalculateAndDisplay();
    }

    // --------------------------------------------------------
    // VISUAL STATE
    // --------------------------------------------------------

    void updateVisuals() {

        setBtnBG(
            m_bigBtn,
            m_selectedSize == WaveSize::Big
                ? BG_ON
                : BG_OFF
        );

        setBtnBG(
            m_miniBtn,
            m_selectedSize == WaveSize::Mini
                ? BG_ON
                : BG_OFF
        );

        setBtnBG(
            m_smallestBtn,
            !m_isRecommended
                ? BG_ON
                : BG_OFF
        );

        setBtnBG(
            m_recBtn,
            m_isRecommended
                ? BG_ON
                : BG_OFF
        );

        for (int i = 0; i < 5; ++i) {
            setBtnBG(
                m_speedBtns[i],
                m_selectedSpeed == m_speedValues[i]
                    ? BG_ON
                    : BG_SPEED_OFF
            );
        }
    }

    // --------------------------------------------------------
    // PLACE BLOCKS
    // --------------------------------------------------------

    void onPlaceBlocks(CCObject*) {

        double tps = 0.0;

        if (!getTPS(tps)) {
            recalculateAndDisplay();
            return;
        }

        const double gap =
            WaveGapCalculator::calculateGap(
                m_selectedSize,
                m_selectedSpeed,
                tps,
                m_isRecommended
            );

        if (
            !std::isfinite(gap) ||
            gap <= 0.0
        ) {
            recalculateAndDisplay();
            return;
        }

        auto editor =
            LevelEditorLayer::get();

        if (
            !editor ||
            !editor->m_objectLayer
        ) {
            return;
        }

        const auto placement =
            calculatePlacement(gap);

        if (!placement.valid) {
            return;
        }

        // Create the lower block.
        auto bottomBlock =
            editor->createObject(
                1,
                placement.bottomPosition,
                true
            );

        if (!bottomBlock) {
            return;
        }

        // Create the upper block at the nearest
        // representable float coordinate.
        auto topBlock =
            editor->createObject(
                1,
                placement.topPosition,
                true
            );

        if (!topBlock) {
            return;
        }

        // Optional automatic selection.
        if (
            Mod::get()->getSettingValue<bool>(
                "auto-select-placed"
            )
        ) {
            if (auto editorUI = EditorUI::get()) {

                editorUI->deselectAll();

                auto selectedArray =
                    CCArray::create();

                selectedArray->addObject(bottomBlock);
                selectedArray->addObject(topBlock);

                editorUI->selectObjects(
                    selectedArray,
                    true
                );
            }
        }

        this->onClose(nullptr);
    }

    // --------------------------------------------------------
    // INITIALIZATION
    // --------------------------------------------------------

    bool init() override {

        if (!Popup::init(340.f, 245.f)) {
            return false;
        }

        this->setTitle(
            "Wave Gap Calculator"
        );

        double defaultTPS =
            Mod::get()->getSettingValue<double>(
                "default-tps"
            );

        std::string defaultMode =
            Mod::get()->getSettingValue<std::string>(
                "default-mode"
            );

        std::string defaultSize =
            Mod::get()->getSettingValue<std::string>(
                "default-size"
            );

        if (
            !std::isfinite(defaultTPS) ||
            defaultTPS <= 0.0
        ) {
            defaultTPS = 240.0;
        }

        m_isRecommended =
            defaultMode == "recommended";

        m_selectedSize =
            defaultSize == "mini"
                ? WaveSize::Mini
                : WaveSize::Big;

        // TPS label.
        auto tpsLabel =
            CCLabelBMFont::create(
                "TPS / FPS:",
                "bigFont.fnt"
            );

        tpsLabel->setScale(0.35f);

        m_mainLayer->addChildAtPosition(
            tpsLabel,
            Anchor::Center,
            { -75.f, 60.f }
        );

        // Unlimited-length input.
        m_tpsInput =
            TextInput::create(
                125.f,
                "240",
                "chatFont.fnt"
            );

        m_tpsInput->setString(
            NumberUtils::format(defaultTPS)
        );

        m_tpsInput->setFilter(
            "0123456789.eE+-"
        );

        // Zero means no character limit in Geode TextInput.
        m_tpsInput->setMaxCharCount(0);

        m_tpsInput->setCallback(
            [this](std::string const&) {
                recalculateAndDisplay();
            }
        );

        m_mainLayer->addChildAtPosition(
            m_tpsInput,
            Anchor::Center,
            { 38.f, 60.f }
        );

        // Size buttons.
        m_bigBtn = makeButton(
            "Big",
            40,
            BG_ON,
            0.5f,
            menu_selector(
                WaveGapPopup::onSelectSizeBig
            )
        );

        m_miniBtn = makeButton(
            "Mini",
            40,
            BG_OFF,
            0.5f,
            menu_selector(
                WaveGapPopup::onSelectSizeMini
            )
        );

        m_smallestBtn = makeButton(
            "Smallest",
            70,
            BG_ON,
            0.5f,
            menu_selector(
                WaveGapPopup::onSelectSmallest
            )
        );

        m_recBtn = makeButton(
            "Recommended",
            110,
            BG_OFF,
            0.5f,
            menu_selector(
                WaveGapPopup::onSelectRecommended
            )
        );

        layoutRow(
            {
                m_bigBtn,
                m_miniBtn,
                m_smallestBtn,
                m_recBtn
            },
            {
                40.f,
                40.f,
                70.f,
                110.f
            },
            24.f,
            6.f
        );

        // Speed buttons.
        std::vector<CCMenuItemSpriteExtra*> speedButtons;
        std::vector<float> speedWidths;

        for (int i = 0; i < 5; ++i) {

            auto button = makeButton(
                m_speedNames[i],
                45,
                BG_SPEED_OFF,
                0.45f,
                menu_selector(
                    WaveGapPopup::onSelectSpeed
                )
            );

            button->setTag(i);

            m_speedBtns[i] = button;

            speedButtons.push_back(button);
            speedWidths.push_back(45.f);
        }

        layoutRow(
            speedButtons,
            speedWidths,
            -10.f,
            4.f
        );

        // Main result.
        m_resultLabel =
            CCLabelBMFont::create(
                "Gap: --- units",
                "bigFont.fnt"
            );

        m_resultLabel->setScale(0.42f);

        m_mainLayer->addChildAtPosition(
            m_resultLabel,
            Anchor::Center,
            { 0.f, -42.f }
        );

        // Rounding information.
        m_roundingLabel =
            CCLabelBMFont::create(
                "",
                "chatFont.fnt"
            );

        m_roundingLabel->setScale(0.55f);

        m_roundingLabel->setColor(
            { 200, 230, 255 }
        );

        m_mainLayer->addChildAtPosition(
            m_roundingLabel,
            Anchor::Center,
            { 0.f, -62.f }
        );

        // Place button.
        auto placeButton =
            CCMenuItemSpriteExtra::create(
                ButtonSprite::create(
                    "Place Gap Blocks",
                    "goldFont.fnt",
                    BG_ON,
                    0.7f
                ),
                this,
                menu_selector(
                    WaveGapPopup::onPlaceBlocks
                )
            );

        m_buttonMenu->addChildAtPosition(
            placeButton,
            Anchor::Center,
            { 0.f, -92.f }
        );

        updateVisuals();
        recalculateAndDisplay();

        return true;
    }

public:

    static WaveGapPopup* create() {

        auto ret = new WaveGapPopup();

        if (ret->init()) {
            ret->autorelease();
            return ret;
        }

        delete ret;
        return nullptr;
    }

};

// ============================================================
// EDITOR UI INTEGRATION
// ============================================================

class $modify(MyEditorUI, EditorUI) {

    bool init(LevelEditorLayer* editor) {

        if (!EditorUI::init(editor)) {
            return false;
        }

        CCNode* buttonSprite = nullptr;

        if (
            auto icon = CCSprite::create(
                "icon.png"_spr
            )
        ) {
            float maxSide = std::max(
                icon->getContentSize().width,
                icon->getContentSize().height
            );

            if (maxSide > 0.f) {
                icon->setScale(
                    30.f / maxSide
                );
            }

            buttonSprite = icon;
        }
        else {
            buttonSprite = ButtonSprite::create(
                "WGC",
                30,
                true,
                "goldFont.fnt",
                "GJ_button_01.png",
                30.f,
                0.35f
            );
        }

        auto button =
            CCMenuItemSpriteExtra::create(
                buttonSprite,
                this,
                menu_selector(
                    MyEditorUI::onOpenWaveGapPopup
                )
            );

        button->setID(
            "wave-gap-calculator-button"_spr
        );

        auto menu = CCMenu::create();

        menu->setID(
            "wave-gap-calculator-menu"_spr
        );

        menu->setPosition({
            0.f,
            0.f
        });

        menu->addChild(button);

        this->addChild(menu, 100);

        auto winSize =
            CCDirector::get()->getWinSize();

        CCPoint position = {
            winSize.width - 114.f,
            winSize.height / 2.f + 62.f
        };

        if (
            auto reference = this->getChildByIDRecursive(
                "view-groups-button"
            )
        ) {
            if (auto parent = reference->getParent()) {

                CCPoint world =
                    parent->convertToWorldSpace(
                        reference->getPosition()
                    );

                CCPoint local =
                    this->convertToNodeSpace(world);

                position = ccp(
                    local.x,
                    local.y - 40.f
                );
            }
        }

        button->setPosition(position);

        return true;
    }

    void onOpenWaveGapPopup(CCObject*) {

        if (auto popup = WaveGapPopup::create()) {
            popup->show();
        }
    }

};
