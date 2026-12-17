// SPDX-License-Identifier: GPL-3.0-or-later
// Windows Visual QA host: loads 0100C1F0051B6000.dll via Eden Duo C ABI,
// exercises mock states & UI actions, and dumps 1240x1080 PPM frames to qa_output/.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "core/mods/dsmod_module_abi.h"
#include "core/mods/dsmod_module_extensions.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

struct HostState {
    std::string last_stage_code;
    std::string last_stage_name;
    std::string last_canvas_src;
    std::filesystem::path romfs_root;
    int64_t coins = 0;
    int64_t balloons = 0;
};

uint64_t host_get_tick(void*) { return 1000; }
uint64_t host_get_heap_begin(void*) { return 0; }
uint64_t host_get_heap_end(void*) { return 0; }
EdenDsmodBool host_is_mapped(void*, uint64_t, uint64_t) { return EDEN_DSMOD_FALSE; }
EdenDsmodBool host_read_mem(void*, uint64_t, void*, size_t) { return EDEN_DSMOD_FALSE; }
const uint8_t* host_get_read_ptr(void*, uint64_t, size_t) { return nullptr; }
EdenDsmodBool host_write_mem(void*, uint64_t, const void*, size_t) { return EDEN_DSMOD_FALSE; }
void host_log(void*, uint32_t level, const char* msg) {
    std::printf("[DSMod:%u] %s\n", level, msg ? msg : "");
}
void host_begin_out(void*) {}
void host_pub_i64(void* ud, const char* name, int64_t val) {
    auto* hs = static_cast<HostState*>(ud);
    if (!name) return;
    if (std::strcmp(name, "mod.banana_coins") == 0) hs->coins = val;
    else if (std::strcmp(name, "mod.red_balloons") == 0) hs->balloons = val;
}
void host_pub_f64(void*, const char*, double) {}
void host_pub_text(void* ud, const char* name, const char* val) {
    auto* hs = static_cast<HostState*>(ud);
    if (!name || !val) return;
    if (std::strcmp(name, "mod.stage_code") == 0) hs->last_stage_code = val;
    else if (std::strcmp(name, "mod.stage_name") == 0) hs->last_stage_name = val;
    else if (std::strcmp(name, "mod.canvas_src") == 0) hs->last_canvas_src = val;
}
void host_pub_addr(void*, const char*, uint64_t) {}
void host_pub_map(void*, const EdenDsmodMapFrame*) {}
void host_end_out(void*) {}
size_t host_read_romfs(void* ud, const char* path, uint64_t offset, void* output, size_t size) {
    auto* hs = static_cast<HostState*>(ud);
    if (!hs || !path || !output || size == 0 || hs->romfs_root.empty())
        return 0;
    const auto full = hs->romfs_root / path;
    std::ifstream in(full, std::ios::binary);
    if (!in)
        return 0;
    in.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    if (!in)
        return 0;
    in.read(static_cast<char*>(output), static_cast<std::streamsize>(size));
    return static_cast<size_t>(in.gcount());
}

EdenDsmodBool host_decode_astc(void*, uint32_t width, uint32_t height, uint32_t bw, uint32_t bh,
                               const uint8_t* input, size_t input_size, uint8_t* output,
                               size_t output_size) {
    if (!input || !output || width == 0 || height == 0 || output_size != static_cast<size_t>(width) * height * 4u)
        return EDEN_DSMOD_FALSE;
    const auto tmp_dir = std::filesystem::temp_directory_path();
    const auto in_p = tmp_dir / "dktf_qa_astc_in.bin";
    const auto out_p = tmp_dir / "dktf_qa_astc_out.bin";
    {
        std::ofstream f(in_p, std::ios::binary | std::ios::trunc);
        if (!f) return EDEN_DSMOD_FALSE;
        f.write(reinterpret_cast<const char*>(input), static_cast<std::streamsize>(input_size));
    }
    char cmd[1024];
    std::snprintf(
        cmd, sizeof(cmd),
        "python -c \"import texture2ddecoder; d=open(r'%s','rb').read(); "
        "b=bytearray(texture2ddecoder.decode_astc(d,%u,%u,%u,%u)); "
        "b[0::4],b[2::4]=b[2::4],b[0::4]; open(r'%s','wb').write(b)\"",
        in_p.string().c_str(), width, height, bw, bh, out_p.string().c_str());
    if (std::system(cmd) != 0)
        return EDEN_DSMOD_FALSE;
    std::ifstream f(out_p, std::ios::binary);
    if (!f) return EDEN_DSMOD_FALSE;
    f.read(reinterpret_cast<char*>(output), static_cast<std::streamsize>(output_size));
    return (static_cast<size_t>(f.gcount()) == output_size) ? EDEN_DSMOD_TRUE : EDEN_DSMOD_FALSE;
}
int64_t host_get_i64(void*, const char*, int64_t fb) { return fb; }
double host_get_f64(void*, const char*, double fb) { return fb; }
const char* host_get_text(void*, const char*) { return nullptr; }

struct CapturedImage {
    uint32_t w = 0;
    uint32_t h = 0;
    std::vector<uint8_t> rgba;
};

void image_sink(void* receiver, uint32_t w, uint32_t h, const uint8_t* pixels, size_t size) {
    auto* img = static_cast<CapturedImage*>(receiver);
    img->w = w;
    img->h = h;
    img->rgba.assign(pixels, pixels + size);
}

bool write_ppm(const std::filesystem::path& path, const CapturedImage& img) {
    std::ofstream out(path, std::ios::binary);
    if (!out)
        return false;
    out << "P6\n" << img.w << " " << img.h << "\n255\n";
    for (size_t i = 0; i < img.rgba.size(); i += 4) {
        out.put(static_cast<char>(img.rgba[i + 0]));
        out.put(static_cast<char>(img.rgba[i + 1]));
        out.put(static_cast<char>(img.rgba[i + 2]));
    }
    return out.good();
}

} // namespace

int main(int argc, char** argv) {
    std::filesystem::path dll_path = "0100C1F0051B6000.dll";
    std::filesystem::path out_dir = "qa_output";
    std::string save_file_path;

    int pos_arg = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--save-file") == 0 && i + 1 < argc) {
            save_file_path = argv[++i];
        } else if (pos_arg == 0) {
            dll_path = argv[i];
            ++pos_arg;
        } else if (pos_arg == 1) {
            out_dir = argv[i];
            ++pos_arg;
        }
    }
    std::filesystem::create_directories(out_dir);

    HMODULE lib = LoadLibraryA(dll_path.string().c_str());
    if (!lib) {
        std::fprintf(stderr, "Failed to load %s (err=%lu)\n", dll_path.string().c_str(), GetLastError());
        return 1;
    }

    auto get_mod = reinterpret_cast<EdenDsmodGetModuleFn>(GetProcAddress(lib, "eden_dsmod_get_module"));
    auto get_ext = reinterpret_cast<EdenDsmodGetExtensionsFn>(GetProcAddress(lib, "eden_dsmod_get_extensions"));
    if (!get_mod || !get_ext) {
        std::fprintf(stderr, "Missing required DSMod exports in %s\n", dll_path.string().c_str());
        FreeLibrary(lib);
        return 1;
    }

    const EdenDsmodModuleApi* mod = get_mod(EDEN_DSMOD_MODULE_ABI_VERSION, EDEN_DSMOD_MODULE_ABI_HASH);
    const EdenDsmodModuleExtensions* ext = get_ext(EDEN_DSMOD_EXT_VERSION, EDEN_DSMOD_EXT_HASH);
    if (!mod || !ext) {
        std::fprintf(stderr, "ABI handshake failed\n");
        FreeLibrary(lib);
        return 1;
    }

    HostState hs{};
    // Auto-detect local/romfs_dump/romfs for live RomFS asset & font extraction in Visual QA
    for (const auto& cand : {std::filesystem::path("local/romfs_dump/romfs"),
                             std::filesystem::path("../local/romfs_dump/romfs"),
                             std::filesystem::path("../../local/romfs_dump/romfs")}) {
        if (std::filesystem::exists(cand / "UI" / "UIPak.pak")) {
            hs.romfs_root = std::filesystem::absolute(cand);
            std::printf("[QA] RomFS root: %s\n", hs.romfs_root.string().c_str());
            break;
        }
    }
    EdenDsmodHostApi host{};
    host.abi_version = EDEN_DSMOD_MODULE_ABI_VERSION;
    host.struct_size = sizeof(EdenDsmodHostApi);
    host.abi_hash = EDEN_DSMOD_MODULE_ABI_HASH;
    host.title_id = UINT64_C(0x0100C1F0051B6000);
    host.userdata = &hs;
    host.get_tick = &host_get_tick;
    host.get_heap_begin = &host_get_heap_begin;
    host.get_heap_end = &host_get_heap_end;
    host.is_mapped = &host_is_mapped;
    host.read_memory = &host_read_mem;
    host.get_read_pointer = &host_get_read_ptr;
    host.write_memory = &host_write_mem;
    host.log = &host_log;
    host.begin_output = &host_begin_out;
    host.publish_i64 = &host_pub_i64;
    host.publish_f64 = &host_pub_f64;
    host.publish_text = &host_pub_text;
    host.publish_address = &host_pub_addr;
    host.publish_map = &host_pub_map;
    host.end_output = &host_end_out;
    host.read_romfs = &host_read_romfs;
    host.get_i64 = &host_get_i64;
    host.get_f64 = &host_get_f64;
    host.get_text = &host_get_text;

    void* inst = mod->create(&host, "{}");
    if (!inst) {
        std::fprintf(stderr, "Module create() returned null\n");
        FreeLibrary(lib);
        return 1;
    }

    EdenDsmodHostExtensions host_ext{};
    host_ext.version = EDEN_DSMOD_EXT_VERSION;
    host_ext.struct_size = sizeof(EdenDsmodHostExtensions);
    host_ext.abi_hash = EDEN_DSMOD_EXT_HASH;
    host_ext.userdata = &hs;
    host_ext.decode_astc = &host_decode_astc;
    ext->configure(inst, &host_ext);

    auto snap = [&](const char* name) {
        mod->sample(inst, &host);
        if (hs.last_canvas_src.empty()) {
            std::fprintf(stderr, "mod.canvas_src was not published for %s\n", name);
            return false;
        }
        CapturedImage img;
        if (!ext->load_image(inst, &host, hs.last_canvas_src.c_str(), &img, &image_sink)) {
            std::fprintf(stderr, "load_image(%s) failed for %s\n", hs.last_canvas_src.c_str(), name);
            return false;
        }
        const auto p = out_dir / (std::string(name) + ".ppm");
        if (!write_ppm(p, img)) {
            std::fprintf(stderr, "Failed to write %s\n", p.string().c_str());
            return false;
        }
        std::printf("[QA] Captured %s (%ux%u) src=%s stage=%s (%s) coins=%lld balloons=%lld\n",
                    name, img.w, img.h, hs.last_canvas_src.c_str(), hs.last_stage_code.c_str(),
                    hs.last_stage_name.c_str(), static_cast<long long>(hs.coins),
                    static_cast<long long>(hs.balloons));
        return true;
    };

    // 1. Title screen (pre-save splash)
    ext->on_action(inst, "qa_set_mock", 1);
    snap("qa_title");

    // 2. save_a (mid-game 2-2 Mountain Mania)
    ext->on_action(inst, "qa_set_mock", 2);
    snap("qa_save_a_stage");

    ext->on_action(inst, "qa_set_non_playable", 1);
    snap("qa_save_a_non_playable");
    ext->on_action(inst, "qa_set_mock", 2);

    ext->on_action(inst, "open_live_tracker", 0);
    snap("qa_save_a_tracker_overlay");
    ext->on_action(inst, "tracker_mode_follow", 0);
    snap("qa_save_a_tracker_follow");
    ext->on_action(inst, "tracker_mode_fit", 0);
    ext->on_action(inst, "close_live_tracker", 0);

    ext->on_action(inst, "tab_world_map", 0);
    ext->on_action(inst, "select_world", 1);
    snap("qa_save_a_world_w1");

    ext->on_action(inst, "world_map_scroll_down", 0);
    ext->on_action(inst, "world_map_scroll_down", 0);
    ext->on_action(inst, "world_map_scroll_down", 0);
    ext->on_action(inst, "world_map_scroll_down", 0);
    snap("qa_save_a_world_w1_scrolled");

    ext->on_action(inst, "select_world", 2);
    snap("qa_save_a_world_w2");

    ext->on_action(inst, "open_modal", 0);
    ext->on_action(inst, "modal_tab_cheats", 0);
    snap("qa_save_a_cheats");

    // 3. save_b (200% Hard Mode save) — toggle Time Attack Progress & Tracker Percentages ON to verify both modes
    ext->on_action(inst, "qa_set_mock", 3);
    ext->on_action(inst, "toggle_ta_targets", 0);
    ext->on_action(inst, "toggle_tracker_percentages", 0);
    snap("qa_save_b_stage");

    ext->on_action(inst, "open_live_tracker", 0);
    snap("qa_save_b_tracker_overlay");
    ext->on_action(inst, "close_live_tracker", 0);

    ext->on_action(inst, "tab_world_map", 0);
    ext->on_action(inst, "select_world", 7);
    snap("qa_save_b_world_w7");

    ext->on_action(inst, "open_modal", 0);
    ext->on_action(inst, "modal_tab_settings", 0);
    snap("qa_save_b_settings");

    mod->destroy(inst);

    // 4. Optional real binary save.bin verification (--save-file)
    if (!save_file_path.empty()) {
        // Escape backslashes for JSON
        std::string escaped;
        for (char ch : save_file_path) {
            if (ch == '\\') escaped += "\\\\";
            else escaped += ch;
        }
        const std::string cfg = "{\"save_file\":\"" + escaped + "\"}";
        void* sf_inst = mod->create(&host, cfg.c_str());
        if (!sf_inst) {
            std::fprintf(stderr, "Failed to create save-file module instance\n");
            FreeLibrary(lib);
            return 1;
        }
        ext->configure(sf_inst, &host_ext);
        auto sf_snap = [&](const char* name) {
            mod->sample(sf_inst, &host);
            CapturedImage img;
            if (!ext->load_image(sf_inst, &host, "module:dktf:ui/canvas", &img, &image_sink))
                return false;
            return write_ppm(out_dir / (std::string(name) + ".ppm"), img);
        };
        sf_snap("qa_savefile_stage");
        ext->on_action(sf_inst, "toggle_ta_targets", 0);
        sf_snap("qa_savefile_stage_ta");
        ext->on_action(sf_inst, "toggle_ta_targets", 0);
        ext->on_action(sf_inst, "open_live_tracker", 0);
        sf_snap("qa_savefile_tracker_overlay");
        ext->on_action(sf_inst, "tracker_mode_follow", 0);
        sf_snap("qa_savefile_tracker_follow");
        ext->on_action(sf_inst, "tracker_mode_fit", 0);
        ext->on_action(sf_inst, "close_live_tracker", 0);
        ext->on_action(sf_inst, "tab_world_map", 0);
        ext->on_action(sf_inst, "select_world", 1);
        sf_snap("qa_savefile_world_w1");
        std::printf("[QA] Captured --save-file renders (%s) coins=%lld balloons=%lld\n",
                    save_file_path.c_str(), static_cast<long long>(hs.coins),
                    static_cast<long long>(hs.balloons));
        mod->destroy(sf_inst);
    }

    FreeLibrary(lib);
    return 0;
}
