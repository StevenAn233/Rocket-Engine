module;

#include "rke_macros.h"

export module AnimationEditorPanel;

import Project;
import Panel;
import Animation;
import String;
import Types;
import AssetAccess;
import AssetsManager;
import Time;
import GTexture;

namespace rke
{
    struct SheetTexture
    {
        GTexture* gtex{};
        float width {};
        float height{};
    };
}

export namespace rke
{
    class RKE_API AnimationEditorPanel : public Panel
    {
    public:
        AnimationEditorPanel(String name);
        ~AnimationEditorPanel() override;

        void on_project_loaded(Project* project);
    private:
        void on_imgui_render() override;

        void clear();
        void open(AssetUUID uuid);

        void clips_managing(AssetsManager& am);
        void selected_clip_editing(AssetsManager& am);
        void preview_panel(AssetsManager& am);

        void anim_popup(AssetsManager& am);
        bool clip_popup(const String& name);

        bool clip_sheet_editing(const SheetTexture& sheet, AnimClip& clip);
    private:
        Project* context_{};
        
        Animation anim_{}; // working copy, written back on demand
        AssetUUID asset_uuid_{ 0 };
        Path asset_path_{};
        bool modified_{ false };

    // states
        String selected_clip_{};
        Size selected_frame_{ 0 };
        float sheet_zoom_{ 1.0f }; // multiplier over "fit the width"

        AnimPlayState preview_{};
        Timer preview_timer_{};
    };
}
