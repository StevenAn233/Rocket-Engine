export module RkDylibLoader;

import Path;
import Types;
import String;
import HeapManager;
import RkDylib;

export namespace rke
{
    class RkDylibLoader
    {
    public:
        RkDylibLoader(Path dir);
        ~RkDylibLoader();

        RkDylibLoader(const RkDylibLoader&) = delete;
        RkDylibLoader& operator=(const RkDylibLoader&) = delete;
        RkDylibLoader(RkDylibLoader&&) = default;
        RkDylibLoader& operator=(RkDylibLoader&&) = default;

        Scope<RkDylib> load_fresh(const String& dylib_name);
    private:
        StringView dylib_postfix();

        Path copy_dylib_file(const String& dylib_name);
        void prune_temp_files();
        void delete_temp_files();
    private:
        Path dylib_dir_;
        uint32 reload_count_{ 0 };
    };
}
