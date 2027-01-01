module;
module PanelRegistry;

import Log;
import FileUtils;

namespace rke
{
    void PanelRegistry::register_panel(Panel* handle, Attrib attrib)
    {
        if(!handle) { CORE_WARN(u8"PanelRegistry: Handle null!"); return; }
        if(config_.contains(handle->get_name()))
            handle->on_ = config_[handle->get_name()];
        if(attribs_.contains(handle))
        {
            CORE_ERROR(u8"PanelRegistry: Panel already registered!");
            return;
        }
        attribs_.emplace(handle, attrib);
    }

    void PanelRegistry::unregister_panel(Panel* handle)
    {
        if(!handle) { CORE_WARN(u8"PanelRegistry: Handle null!"); return; }
        auto it{ attribs_.find(handle) };
        if(it != attribs_.end())
        {
            config_[handle->get_name()] = handle->on();
            attribs_.erase(it);
        }
        else CORE_WARN(u8"PanelRegistry: Handle not found!");
    }

    void PanelRegistry::serialize_to(ConfigWriter& writer)
    {
        for(auto& [handle, _] : attribs_)
            config_[handle->get_name()] = handle->on();
        writer.begin_map(u8"Panels");
        for(const auto& config : config_)
            writer.write(config.first, config.second);
        writer.end_map();
    }

    void PanelRegistry::deserialize_from(const ConfigReader& reader)
    {
        Scope<ConfigReader> panels{ reader.get_child(u8"Panels") };
        if(panels) panels->for_each
            ([this](String name, Scope<ConfigReader> panel_on)
                { config_[name] = panel_on->as<bool>(true); });
    }

    void PanelRegistry::render_all()
    {
        for(const auto& [handle, _] : attribs_)
        {
            if(handle->on() && !handle->hidden())
                handle->on_imgui_render();
        }
    }

    void PanelRegistry::render_switches_menubar()
    {
        std::vector<Panel*> panel_list{};
        for(auto& [handle, attrib]: attribs_)
        {
            if(attrib.always_on) continue;
            panel_list.push_back(handle);
        }
        std::sort(panel_list.begin(), panel_list.end(),
            [](const Panel* lhs, const Panel* rhs)
            {
                CORE_ASSERT(lhs && rhs, u8"PanelRegistry: Handle null!");
                return lhs->get_name() < rhs->get_name();
            });
        for(Panel* handle : panel_list)
            ImGui::MenuItem(handle->get_name().raw(), "", &(handle->on_));
    }
}
