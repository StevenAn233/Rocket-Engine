module;
module EditorSettingPanel;

import EditorLayer;

namespace rke
{
    EditorSettingPanel::EditorSettingPanel(String name, EditorLayer* owner)
        : Panel(std::move(name)), owner_(owner)
        { CORE_ASSERT(owner_, u8"EditorSettingPanel: Owner null!"); }

    EditorSettingPanel::~EditorSettingPanel() {}

    void EditorSettingPanel::save_to(ConfigWriter& writer)
    {
        Project* project{ owner_->context_ };
        if(project) {
            writer.begin_map(u8"Last Project");
            writer.write(u8"Directory", project->get_project_dir().string());
            writer.write(u8"Name", project->get_name());

            auto* scene_edit{ owner_->scene_edit_ };
            writer.write(u8"Scene Edit", scene_edit ? scene_edit->get_name() : String{});

            writer.end_map();
        }

        writer.begin_map(u8"Style");
        writer.write(u8"Font Scale", font_scale_);
        writer.end_map();
    }

    void EditorSettingPanel::load_from(const ConfigReader& reader)
    {
        if(!reader.is_map())
        {
            CORE_ERROR(u8"EditorSettingPanel: Reader format incorrect!");
            return;
        }
        auto project_data{ reader.get_child(u8"Last Project") };
        if(project_data) {
            String project_dir{ project_data->get_at(u8"Directory", String{}) };
            String project_name{ project_data->get_at(u8"Name", String{}) };
            app().load_project(project_dir, project_name);

            String scene_edit_name{ project_data->get_at(u8"Scene Edit", String{}) };
            if(!scene_edit_name.empty()) owner_->load_scene_edit(scene_edit_name);
        }
        
        auto style_data{ reader.get_child(u8"Style") };
        if(style_data) {
            font_scale_ = style_data->get_at(u8"Font Scale", font_scale_);
            ImGui::GetIO().FontGlobalScale = font_scale_;
        }
    }

    void EditorSettingPanel::on_imgui_render()
    {
        ImGui::PushID(get_name().raw());
        ImGui::Begin (get_name().raw());

        if(!ImGui::BeginTabBar("##editor_settings_tabs")) goto end;
        if(ImGui::BeginTabItem("Viewport"))
        {
            layout::tree_node_branch<u8"Camera">([&]()
            {
                ImGui::BeginDisabled(owner_->testing());
                owner_->editor_cam_.on_imgui_render();
                ImGui::EndDisabled();
            });

            layout::tree_node_branch<u8"Gizmo">([&]()
            {
                ImGui::BeginDisabled(owner_->testing());
                if(ImGui::RadioButton("Translate", gizmo_mode_ == gizmo::Mode::Translate))
                    gizmo_mode_ = gizmo::Mode::Translate;
                ImGui::SameLine();
                if(ImGui::RadioButton("Rotate", gizmo_mode_ == gizmo::Mode::Rotate))
                    gizmo_mode_ = gizmo::Mode::Rotate;
                ImGui::SameLine();
                if(ImGui::RadioButton("Scale", gizmo_mode_ == gizmo::Mode::Scale))
                    gizmo_mode_ = gizmo::Mode::Scale;
                ImGui::EndDisabled();
            });
            ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Style"))
        {
            layout::tree_node_branch<u8"Font">([&]()
            {
                if(layout::drag_float_control<u8"Scale">
                    (font_scale_, 0.01f, 1.0f, glm::vec2(0.5f, 2.0f), u8"%.2f")
                ) ImGui::GetIO().FontGlobalScale = font_scale_;
            });
            ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Post-Process"))
        {
            layout::tree_node_branch<u8"Plane Boxes">([this]
                { owner_->planebox_outline_->on_imgui_render(); });
            layout::tree_node_branch<u8"Hovering Outline">([this]
                { owner_->hovering_outline_->on_imgui_render(); });
            layout::tree_node_branch<u8"Selected Outline">([this]
                { owner_->selected_outline_->on_imgui_render(); });
            layout::tree_node_branch<u8"Fxaa">([this]
                { owner_->fxaa_->on_imgui_render(); });
            layout::tree_node_branch<u8"Tone Mapping">([this]
                { owner_->tone_mapping_->on_imgui_render(); });
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    end:
        ImGui::End();
        ImGui::PopID();
    }
}
