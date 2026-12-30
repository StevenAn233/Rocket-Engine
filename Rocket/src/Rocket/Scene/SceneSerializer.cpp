module;
module SceneSerializer;

import Log;
import Types;
import Components;
import FileUtils;
import GTexture;
import Project;
import RkDylibLoader;

namespace rke
{
    bool SceneSerializer::serialize(const Scene& scene, const Path& filepath)
    {
        CORE_ASSERT(!scene.temporary_, u8"SceneRenderer:"
            u8" Can't serialize temporary scene!");
        Scope<ConfigWriter> writer{ ConfigWriter::create() };
        writer->begin_map();

        writer->write(u8"Scene", scene.get_name());
        if(const auto* physics_engine{ scene.physics_engine_.get() })
        {
            writer->begin_map(u8"Physics");
            writer->write(u8"Gravity", physics_engine->get_gravity());
            writer->write(u8"Plane", physics_engine->get_plane().get_define());
            writer->end_map();
        }

        writer->begin_array(u8"Entities");
        scene.for_each_entity([&](Entity entity)
            { if(entity.is_valid()) serialize_entity(*(writer.get()), entity); });
        writer->end_array();

        Entity selected{ scene.get_selected_entity() };
        writer->write(u8"Selected Entity", selected.is_valid() ? selected.get_uuid().value() : 0);

        Entity master_cam{ scene.get_master_camera() };
        writer->write(u8"Master Camera", master_cam.is_valid() ? master_cam.get_uuid().value() : 0);

        Entity demo_cam{ scene.get_demo_camera() };
        writer->write(u8"Demo Camera", demo_cam.is_valid() ? demo_cam.get_uuid().value() : 0);

        if(serialize_hook_) serialize_hook_(scene, *(writer.get()));

        writer->end_map();

        file::check_to_create_dir(filepath);
        if(writer->push_to_file(filepath)) { scene.modified_ = false; return true; }
        CORE_ERROR(u8"SceneSerializer: Failed to serialize scene '{}'!", filepath);
        return false;
    }

    bool SceneSerializer::deserialize(Scene& scene, const Path& filepath)
    {
        CORE_ASSERT(!scene.temporary_, u8"SceneRenderer:"
            u8" Can't deserialize to temporary scene!");
        if(!filepath.exists()) {
            CORE_ERROR(u8"SceneSerializer: File '{}' doesn't exist!", filepath);
            return false;
        }
        if(!filepath.string().ends_with(u8".rkscene")) {
            CORE_ERROR(u8"SceneSerializer: '{}' isn't a .rkscene file!", filepath);
            return false;
        }

        Scope<ConfigReader> reader{ ConfigReader::create(filepath) };
        
        Scope<ConfigReader> entities{ reader->get_child(u8"Entities") };
        if(!entities) {
            CORE_WARN(u8"SceneSerializer: No entities found in file '{}'!", filepath);
            return false;
        }
        if(!entities->is_array()) {
            CORE_WARN(u8"SceneSerializer: File format incorrect!");
            return false;
        }
        // When you traverse a Sequence, each time you get a Node.
        // When you traverse a Map, each time you get a pair<Node, Node>.

        scene.clear();
        scene.set_name(reader->get_at(u8"Scene", String{}));
        auto* physics_engine{ scene.physics_engine_.get() };
        if(reader->has_key(u8"Physics") && physics_engine)
        {
            Scope<ConfigReader> physics{ reader->get_child(u8"Physics") };
            glm::vec3 gval{ physics->get_at(u8"Gravity", glm::vec3(0.0f, -9.81f, 0.0f)) };
            physics_engine->set_gravity(gval);
            glm::vec4 axis{ physics->get_at(u8"Plane", glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)) };
            physics_engine->set_plane(axis);
        }

        std::vector<std::pair<UUID, UUID>> links{};
        entities->for_each([&scene, &links](Scope<ConfigReader> config)
        {
            const UUID uuid{ config->get_at(u8"Entity", 0ui64) };
            const UUID parent_uuid{ config->get_at(u8"Parent", 0ui64) };
            if(!parent_uuid.empty() && parent_uuid != uuid)
                links.emplace_back(uuid, parent_uuid);
            deserialize_entity(scene, *(config.get()));
        });

        for(const auto& [child_uuid, parent_uuid] : links)
        {
            Entity child{ scene.get_entity(child_uuid) };
            Entity parent{ scene.get_entity(parent_uuid) };
            if(!child.is_valid() || !parent.is_valid()) continue;
            scene.set_parent(child.get_handle(), parent.get_handle());
        }

        if(reader->has_key(u8"Selected Entity")) {
            UUID uuid{ reader->get_at(u8"Selected Entity", 0ui64) };
            scene.set_selected_entity(uuid);
        }
        else scene.set_selected_entity(entity_handle_null);

        if(reader->has_key(u8"Master Camera")) {
            UUID uuid{ reader->get_at(u8"Master Camera", 0ui64) };
            scene.set_master_camera(uuid);
        }
        else scene.set_master_camera(entity_handle_null);

        if(reader->has_key(u8"Demo Camera")) {
            UUID uuid{ reader->get_at(u8"Demo Camera", 0ui64) };
            scene.set_demo_camera(uuid);
        }
        else scene.set_demo_camera(entity_handle_null);

        if(deserialize_hook_) deserialize_hook_(scene, *(reader.get()));

        scene.get_master_camera();
        scene.modified_ = false; // just loaded, nothing changed
        return true;
    }

    void SceneSerializer::set_serialize_hook(SerializeHook hook)
        { serialize_hook_ = std::move(hook); }
    void SceneSerializer::set_deserialize_hook(DeserializeHook hook)
        { deserialize_hook_ = std::move(hook); }

    void SceneSerializer::serialize_entity(ConfigWriter& writer, Entity entity)
    {
        CORE_ASSERT(entity.is_valid(), u8"SceneSerializer: Entity invalid!");
        
        const auto& ic{ entity.get<IdentityComponent>() };
        if(ic.uuid.empty()) return;

        writer.begin_map();
        writer.write(u8"Entity", ConfigValue(ic.uuid.value()));
        writer.write(u8"Tag", ConfigValue(String(ic.tag)));

        const Entity parent{ entity.get_parent() };
        writer.write(u8"Parent", ConfigValue(parent.is_valid() ? parent.get_uuid().value() : 0));
        
        if(entity.has<TransformComponent>())
        {
            writer.begin_map(u8"Transform Component");

            const auto& tc{ entity.get<TransformComponent>() };
            writer.write(u8"Translation", ConfigValue(tc.translation));
            writer.write(u8"Rotation", ConfigValue(glm::vec4
                { tc.rotation.x, tc.rotation.y, tc.rotation.z, tc.rotation.w }));
            writer.write(u8"Shear", ConfigValue(tc.shear ));
            writer.write(u8"Scale", ConfigValue(tc.scale ));
            writer.write(u8"Anchor",ConfigValue(tc.anchor));

            writer.end_map();
        }

        if(entity.has<CameraComponent>())
        {
            writer.begin_map(u8"Camera Component");

            const auto& camera_com{ entity.get<CameraComponent>() };
            const auto& cam{ camera_com.camera };
            writer.write(u8"Projection Type"  , ConfigValue(cam.get_current_type_int        ()));
            writer.write(u8"Perspective FOV"  , ConfigValue(cam.get_perspective_vertical_fov()));
            writer.write(u8"Perspective Far"  , ConfigValue(cam.get_perspective_far_clip    ()));
            writer.write(u8"Perspective Near" , ConfigValue(cam.get_perspective_near_clip   ()));
            writer.write(u8"Orthographic Size", ConfigValue(cam.get_orthographic_size       ()));
            writer.write(u8"Orthographic Far" , ConfigValue(cam.get_orthographic_far_clip   ()));
            writer.write(u8"Orthographic Near", ConfigValue(cam.get_orthographic_near_clip  ()));

            writer.write(u8"Fixed Aspect-Ratio", ConfigValue(camera_com.aspect_ratio_fixed));

            writer.end_map();
        }

        if(entity.has<SpriteComponent>())
        {
            writer.begin_map(u8"Sprite Component");

            const auto& sc{ entity.get<SpriteComponent>() };
            writer.write(u8"Color", ConfigValue(sc.color));
            writer.write(u8"Blending Mode", static_cast<uint32>(sc.blending_mode));
            writer.write(u8"Rendering Layer", ConfigValue(sc.rendering_layer));

            writer.end_map();
        }

        if(entity.has<TextureComponent>())
        {
            writer.begin_map(u8"Texture Component");

            const auto& txc{ entity.get<TextureComponent>() };
            writer.write(u8"Texture", ConfigValue(txc.tex_uuid.value()));
            
            writer.write(u8"Filt", static_cast<int>(txc.gtex_settings.filt));
            writer.write(u8"Wrap", static_cast<int>(txc.gtex_settings.wrap));
            writer.write(u8"sRGB", txc.gtex_settings.srgb);

            writer.write(u8"Cell Size", ConfigValue(txc.cell_size));
            writer.write(u8"Cell Coords", ConfigValue(txc.cell_coords));

            writer.end_map();
        }

        if(entity.has<AnimatorComponent>())
        {
            writer.begin_map(u8"Animator Component");

            const auto& ac{ entity.get<AnimatorComponent>() };
            writer.write(u8"Animation", ConfigValue(ac.anim_uuid.value()));
            writer.write(u8"Clip Name", ConfigValue(ac.get_clip()));
            writer.write(u8"Filt", static_cast<int>(ac.gtex_settings.filt));
            writer.write(u8"Wrap", static_cast<int>(ac.gtex_settings.wrap));
            writer.write(u8"sRGB", ac.gtex_settings.srgb);

            writer.end_map();
        }

        if(entity.has<Rigidbody2DComponent>())
        {
            writer.begin_map(u8"Rigidbody 2D Component");

            const auto& rbc{ entity.get<Rigidbody2DComponent>() };
            writer.write(u8"Type", static_cast<uint32>(rbc.type));
            writer.write(u8"Rotation Fixed", ConfigValue(rbc.rotation_fixed));
            writer.write(u8"Velocity", ConfigValue(rbc.velocity));
            writer.write(u8"Angular Velocity", ConfigValue(rbc.angular_velocity));

            writer.end_map();
        }

        if(entity.has<BoxCollider2DComponent>())
        {
            writer.begin_map(u8"Box Collider 2D Component");

            const auto& bcc{ entity.get<BoxCollider2DComponent>() };
            writer.write(u8"Collider Type", static_cast<uint32>(bcc.type));
            writer.write(u8"Physics Layer", static_cast<uint32>(bcc.layer_index));
            writer.write(u8"Offset", ConfigValue(bcc.offset));
            writer.write(u8"Collider Scale", ConfigValue(bcc.size_scale));
            writer.write(u8"Density", ConfigValue(bcc.density));
            writer.write(u8"Friction", ConfigValue(bcc.friction));
            writer.write(u8"Restitution", ConfigValue(bcc.restitution));

            writer.end_map();
        }

        if(entity.has<NativeScriptComponent>())
        {
            writer.begin_map(u8"Native-Script Component");

            const auto& nsc{ entity.get<NativeScriptComponent>() };
            const auto* dylib{ entity.get_owner()->get_owner()->get_dylib() };
            String name{ dylib ?
                dylib->get_script_name(nsc.script_type) : String{} };
            writer.write(u8"Script Name", ConfigValue(name));

            Script* script{ entity.get_script() };
            if(script) script->on_serialize(writer);

            writer.end_map();
        }

        writer.end_map();
    }

    void SceneSerializer::deserialize_entity(Scene& scene, const ConfigReader& reader)
    {
        UUID uuid{ reader.get_at(u8"Entity", 0ui64) };
        String name{ reader.get_at(u8"Tag", String{}) };
        Entity entity{ scene.create_entity(entity_handle_null, name, uuid) };

        Scope<ConfigReader> tc_reader{ reader.get_child(u8"Transform Component") };
        if(tc_reader) {
            auto& tc{ entity.get_mut<TransformComponent>() };
            tc.translation = tc_reader->get_at(u8"Translation", tc.translation);
            
            const glm::vec4 q{ tc_reader->get_at(u8"Rotation",
                glm::vec4{ 0.0f, 0.0f, 0.0f, 1.0f }) };
            tc.rotation = glm::quat{ q.w, glm::vec3(q) };

            tc.shear = tc_reader->get_at(u8"Shear" , tc.shear );
            tc.scale = tc_reader->get_at(u8"Scale" , tc.scale );
            tc.anchor= tc_reader->get_at(u8"Anchor", tc.anchor);
        }

        Scope<ConfigReader> cc_reader{ reader.get_child(u8"Camera Component") };
        if(cc_reader) {
            auto& cc{ entity.emplace<CameraComponent>() };
            cc.aspect_ratio_fixed = cc_reader->get_at(u8"Fixed Aspect-Ratio", false);

            cc.camera.set_current_type(cc_reader->get_at(u8"Projection Type", 0));
            cc.camera.set_perspective (
                cc_reader->get_at(u8"Perspective FOV" , glm::radians(45.0f)),
                cc_reader->get_at(u8"Perspective Near", 0.01f ),
                cc_reader->get_at(u8"Perspective Far" , 100.0f));
            cc.camera.set_orthographic (
                cc_reader->get_at(u8"Orthographic Size",  10.0f),
                cc_reader->get_at(u8"Orthographic Near", -10.0f),
                cc_reader->get_at(u8"Orthographic Far" ,  10.0f));
        }

        Scope<ConfigReader> sc_reader{ reader.get_child(u8"Sprite Component") };
        if(sc_reader) {
            auto& sc{ entity.emplace<SpriteComponent>() };
            sc.color = sc_reader->get_at(u8"Color", glm::vec4(1.0f));
            sc.blending_mode = static_cast<BlendingMode>(sc_reader->get_at(u8"Blending Mode", 0ui32));
            sc.rendering_layer = sc_reader->get_at(u8"Rendering Layer", 0);
        }

        Scope<ConfigReader> txc_reader{ reader.get_child(u8"Texture Component") };
        if(txc_reader) {
            auto& txc{ entity.emplace<TextureComponent>() };
            txc.tex_uuid = AssetUUID(txc_reader->get_at(u8"Texture", 0ui64));
            auto& am{ scene.get_owner()->get_assets_manager_mut() };
            am.resolve(txc.resolved_tex, txc.tex_uuid);

            txc.gtex_settings.filt = static_cast<GTexture::FiltFormat>
                (txc_reader->get_at(u8"Filt", 0));
            txc.gtex_settings.wrap = static_cast<GTexture::WrapFormat>
                (txc_reader->get_at(u8"Wrap", 0));
            txc.gtex_settings.srgb = txc_reader->get_at(u8"sRGB", true);

            txc.cell_size = txc_reader->get_at(u8"Cell Size", txc.cell_size);
            txc.cell_coords = txc_reader->get_at(u8"Cell Coords", txc.cell_coords);
        }

        Scope<ConfigReader> ac_reader{ reader.get_child(u8"Animator Component") };
        if(ac_reader) {
            auto& ac{ entity.emplace<AnimatorComponent>() };
            ac.anim_uuid = AssetUUID(ac_reader->get_at(u8"Animation", 0ui64));
            String clip_name{ ac_reader->get_at(u8"Clip Name", String{}) };
            if(!clip_name.empty()) ac.set_clip(clip_name);
            ac.gtex_settings.filt = static_cast<GTexture::FiltFormat>
                (ac_reader->get_at(u8"Filt", 0));
            ac.gtex_settings.wrap = static_cast<GTexture::WrapFormat>
                (ac_reader->get_at(u8"Wrap", 0));
            ac.gtex_settings.srgb = ac_reader->get_at(u8"sRGB", true);
        }

        Scope<ConfigReader> rbc_reader{ reader.get_child(u8"Rigidbody 2D Component") };
        if(rbc_reader) {
            auto& rbc{ entity.emplace<Rigidbody2DComponent>() };
            rbc.type = static_cast<BodyType>(rbc_reader->get_at(u8"Type", 0ui32));
            rbc.rotation_fixed = rbc_reader->get_at(u8"Rotation Fixed", false);
            rbc.velocity = rbc_reader->get_at(u8"Velocity", glm::vec2(0.0f));
            rbc.angular_velocity = rbc_reader->get_at(u8"Angular Velocity", 0.0f);
        }

        Scope<ConfigReader> bcc_reader{ reader.get_child(u8"Box Collider 2D Component") };
        if(bcc_reader) {
            auto& bcc{ entity.emplace<BoxCollider2DComponent>() };
            bcc.type = static_cast<ColliderType>(bcc_reader->get_at(u8"Collider Type", 0u));
            bcc.layer_index = bcc_reader->get_at(u8"Physics Layer", 0ui32);
            bcc.offset = bcc_reader->get_at(u8"Offset", glm::vec2(0.0f));
            bcc.size_scale = bcc_reader->get_at(u8"Collider Scale", glm::vec2(1.0f));
            bcc.density = bcc_reader->get_at(u8"Density", 1.0f);
            bcc.friction = bcc_reader->get_at(u8"Friction", 0.5f);
            bcc.restitution = bcc_reader->get_at(u8"Restitution", 0.0f);
        }

        Scope<ConfigReader> nsc_reader{ reader.get_child(u8"Native-Script Component") };
        if(nsc_reader) {
            auto& nsc{ entity.emplace<NativeScriptComponent>() };
            const auto* dylib{ scene.get_owner()->get_dylib() };
            if(dylib) {
                String name{ nsc_reader->get_at(u8"Script Name", String{}) };
                const ScriptType type{ dylib->get_script_type(name) };
                nsc.script_type = type;

                Scope<Script> script{ dylib->construct_script(type) };
                if(script) script->on_deserialize(*nsc_reader);
                else if(type != script_type_null)
                {
                    CORE_WARN(u8"SceneSerializer: Failed to create script!");
                    nsc.script_type = script_type_null;
                }

                ScriptManager& script_manager{ *scene.script_manager_ };
                script_manager.init_script(script.get(), entity.get_handle());
                auto& script_cache{ script_manager.script_cache_ };

                const auto& storage{ scene.registry_->storage<NativeScriptComponent>() };
                const Size index{ storage.index(static_cast<entt::entity>(entity.get_handle())) };
                CORE_ASSERT(index < script_cache.size(), u8"SceneSerializer: Index out of bound!");
                script_cache[index] = std::move(script);
            }
        }
    }
}
