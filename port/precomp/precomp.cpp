/* The shader precompile (docs/linux.md 1.28), in the Linux builds: on lavapipe a level's first frame took 2.6 to
 * 3.7 s with cold shader caches, because llvmpipe compiles its shader variants with LLVM when a draw first uses
 * them (1.27). So the port records every pipeline state the game draws with, per level, and at the end of the
 * level's next load draws each one once off-screen while the loading screen is up, so the driver compiles them
 * then; DXVK's own wait (port/shim/dxvk.c) follows.
 *
 * - The recording: a proxy IDirect3DDevice9 (device.h) in front of DXVK's, from d3dCreateDevice on. It keeps the
 *   state a draw's pipeline depends on, as DXVK 3.2.1's d3d9 builds its pipeline key and spec constants and as
 *   lavapipe keys the variants it compiles at draw time: the shaders (their bytecode's hash), the vertex
 *   declaration and the streams' strides, the primitive type, the blend, depth, stencil, raster, alpha-test, fog
 *   and point states, the fixed-function texture stages, the formats of the render targets and the depth buffer,
 *   and the types and formats of the textures the shaders sample. Each texture layout (type, format, size, levels)
 *   with a sampler state (filters, address modes) the draws use is a record of its own: lavapipe compiles a
 *   sampling function per pair when a pixel first samples it, shared by all shaders, and nothing else depends on
 *   them. States that don't change the pipeline when their enable is off are reset to D3D9's defaults
 *   first, so a draw adds a record only when something that selects a pipeline is new. StretchRect's formats too
 *   (DXVK's blits).
 * - The record: one file per level in the user folder (BH_SHADER_RECORD_DIR; by default <user folder>/EIDOS/
 *   BIONICLE Heroes/shaders/LEVEL.txt): a version line, the shaders' bytecode and one line per state, each line
 *   with a CRC; written to a temporary file and renamed, merged with what the file already holds; every few
 *   seconds while new states come, and when the level changes or the game ends.
 * - The precompile: bh_precomp_level_loaded (LoadLevelFn's end) hands the level to the main thread, which does it
 *   in slices of about 100 ms before its next Presents (the loading screen stays up, slowed); without the loader
 *   thread it runs there and then. For each record: its shaders made again from the bytecode (DXVK keeps one
 *   module per bytecode, so the game's own shaders get the same pipelines), small render targets, textures and a
 *   vertex buffer of the formats recorded, the states set, one triangle drawn; then each sampler state once with
 *   a shader of our own over the whole target (llvmpipe compiles a sampler's code when a pixel first samples
 *   it), and the blits. Then an event query waits until lavapipe has run them all, DXVK's workers are waited for
 *   (they build the optimized pipelines the first draws queued), and the draws go once more for those. The
 *   device's state is kept in a state block and put back after each slice, with the render targets and the depth
 *   buffer, so the game's own caches of it stay true; the game's state isn't touched at all.
 *
 * BH_SHADER_PRECOMPILE=0 turns it all off (no proxy). game.log gets "shader precompile: ..." lines. Our own code. */
#include <d3d9.h>

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "device.h"
#include "precomp.h"

extern "C" void bh_port_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
extern "C" void bh_user_folder(char *path, size_t size);

namespace bhprecomp {
namespace {

typedef std::vector<uint32_t> Words;

const char kHeader[] = "BIONICLE Heroes shader states 1";
enum : uint32_t { KIND_DRAW = 1, KIND_BLIT = 2, KIND_SAMPLER = 3 };
constexpr DWORD kFetch4 = MAKEFOURCC('G', 'E', 'T', '4'); /* D3DSAMP_MIPMAPLODBIAS's value that turns on fetch4 */
constexpr int kSamplers = 20; /* 0-15 the pixel samplers, 16-19 D3DVERTEXTEXTURESAMPLER0-3 */
constexpr int kStages = 8;
constexpr size_t kMaxRecords = 8192; /* per level */
constexpr UINT kVertexStride = 512;  /* the precompile's vertex buffer: three vertices of up to this */

/* The render states that select a pipeline (DXVK's blend, depth-stencil, rasterizer, multisample and alpha-test
 * state and its spec constants: fog, clip planes, point sprites, global specular; lavapipe's depth bias). */
const D3DRENDERSTATETYPE kStates[] = {
    D3DRS_ZENABLE, D3DRS_FILLMODE, D3DRS_SHADEMODE, D3DRS_ZWRITEENABLE, D3DRS_ALPHATESTENABLE, D3DRS_SRCBLEND,
    D3DRS_DESTBLEND, D3DRS_CULLMODE, D3DRS_ZFUNC, D3DRS_ALPHAFUNC, D3DRS_ALPHABLENDENABLE, D3DRS_FOGENABLE,
    D3DRS_SPECULARENABLE, D3DRS_FOGTABLEMODE, D3DRS_STENCILENABLE, D3DRS_STENCILFAIL, D3DRS_STENCILZFAIL,
    D3DRS_STENCILPASS, D3DRS_STENCILFUNC, D3DRS_STENCILMASK, D3DRS_STENCILWRITEMASK, D3DRS_CLIPPLANEENABLE,
    D3DRS_FOGVERTEXMODE, D3DRS_POINTSPRITEENABLE, D3DRS_POINTSCALEENABLE, D3DRS_MULTISAMPLEANTIALIAS,
    D3DRS_COLORWRITEENABLE, D3DRS_BLENDOP, D3DRS_SLOPESCALEDEPTHBIAS, D3DRS_ANTIALIASEDLINEENABLE,
    D3DRS_TWOSIDEDSTENCILMODE, D3DRS_CCW_STENCILFAIL, D3DRS_CCW_STENCILZFAIL, D3DRS_CCW_STENCILPASS,
    D3DRS_CCW_STENCILFUNC, D3DRS_COLORWRITEENABLE1, D3DRS_COLORWRITEENABLE2, D3DRS_COLORWRITEENABLE3,
    D3DRS_SRGBWRITEENABLE, D3DRS_DEPTHBIAS, D3DRS_SEPARATEALPHABLENDENABLE, D3DRS_SRCBLENDALPHA,
    D3DRS_DESTBLENDALPHA, D3DRS_BLENDOPALPHA,
};
constexpr int kNumStates = sizeof(kStates) / sizeof(kStates[0]);
/* The fixed-function texture stage states DXVK's pixel ubershader is specialised on. */
const D3DTEXTURESTAGESTATETYPE kStageStates[] = {
    D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_COLORARG2, D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2,
    D3DTSS_COLORARG0, D3DTSS_ALPHAARG0, D3DTSS_RESULTARG, D3DTSS_TEXTURETRANSFORMFLAGS,
};

double now_ms() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

uint64_t fnv(const void *data, size_t size) {
    const unsigned char *p = static_cast<const unsigned char *>(data);
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < size; i++) {
        h = (h ^ p[i]) * 0x100000001b3ull;
    }
    return h;
}

uint32_t crc32(const char *data, size_t size) {
    static uint32_t table[256];
    if (table[1] == 0) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) {
                c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
            }
            table[i] = c;
        }
    }
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < size; i++) {
        c = table[(c ^ (unsigned char)data[i]) & 0xff] ^ (c >> 8);
    }
    return c ^ 0xffffffffu;
}

int sampler_index(DWORD sampler) {
    if (sampler < 16) {
        return (int)sampler;
    }
    if (sampler >= D3DVERTEXTEXTURESAMPLER0 && sampler <= D3DVERTEXTEXTURESAMPLER3) {
        return 16 + (int)(sampler - D3DVERTEXTEXTURESAMPLER0);
    }
    return -1;
}

DWORD sampler_api(int index) {
    return index < 16 ? (DWORD)index : D3DVERTEXTEXTURESAMPLER0 + (DWORD)(index - 16);
}

bool pot(UINT n) {
    return n != 0 && (n & (n - 1)) == 0;
}

/* A shader's bytecode: its hash, version token, the samplers it declares (ps_1_x: the four or six stages) and the
 * bool constants it reads (DXVK specialises on those only). */
struct ShaderInfo {
    uint64_t hash;
    uint32_t version;
    uint32_t samplers;
    uint32_t bools;
};

ShaderInfo analyse(const uint32_t *code, size_t words) {
    ShaderInfo s = {fnv(code, words * 4), words != 0 ? code[0] : 0, 0, 0};
    uint32_t major = (s.version >> 8) & 0xff, minor = s.version & 0xff;
    bool pixel = (s.version >> 16) == 0xffff;

    if (pixel && major < 2) {
        s.samplers = minor >= 4 ? 0x3f : 0x0f;
        return s;
    }
    if (!pixel && major < 3) {
        return s;
    }
    for (size_t i = 1; i < words;) {
        uint32_t t = code[i];
        if (t == 0x0000ffff) {
            break;
        }
        if ((t & 0xffff) == 0xfffe) { /* a comment */
            i += 1 + ((t >> 16) & 0x7fff);
            continue;
        }
        uint32_t op = t & 0xffff, len = (t >> 24) & 0xf;
        if (op == 31 /* D3DSIO_DCL */ && i + 2 < words) {
            uint32_t reg = code[i + 2];
            if ((((reg >> 28) & 7) | ((reg >> 8) & 0x18)) == 10 /* D3DSPR_SAMPLER */) {
                s.samplers |= 1u << ((reg & 0x7ff) & 31);
            }
        } else if (op != 81 && op != 82 && op != 83 /* not DEF, DEFI, DEFB: their values aren't registers */) {
            for (uint32_t k = 1; k <= len && i + k < words; k++) {
                uint32_t reg = code[i + k];
                if ((reg & 0x80000000u) && (((reg >> 28) & 7) | ((reg >> 8) & 0x18)) == 14 /* D3DSPR_CONSTBOOL */) {
                    s.bools |= 1u << ((reg & 0x7ff) & 15);
                }
            }
        }
        i += 1 + len;
    }
    return s;
}

/* A bound texture's part of the key: its type, format and flags (more than one level, each size a power of two,
 * render target or depth usage: lavapipe's sampling code depends on them). */
struct TexInfo {
    uint32_t type, format, flags, width, height, depth, levels;
};

TexInfo tex_info(IDirect3DBaseTexture9 *t) {
    TexInfo r = {0, 0, 0, 0, 0, 0, 0};
    UINT w = 1, h = 1, d = 1;
    DWORD usage = 0;

    if (t == nullptr) {
        return r;
    }
    r.type = t->GetType();
    if (r.type == D3DRTYPE_TEXTURE || r.type == D3DRTYPE_CUBETEXTURE) {
        D3DSURFACE_DESC s;
        HRESULT hr = r.type == D3DRTYPE_TEXTURE ? static_cast<IDirect3DTexture9 *>(t)->GetLevelDesc(0, &s)
                                                : static_cast<IDirect3DCubeTexture9 *>(t)->GetLevelDesc(0, &s);
        if (FAILED(hr)) {
            return TexInfo{0, 0, 0, 0, 0, 0, 0};
        }
        r.format = s.Format, w = s.Width, h = s.Height, usage = s.Usage;
    } else if (r.type == D3DRTYPE_VOLUMETEXTURE) {
        D3DVOLUME_DESC v;
        if (FAILED(static_cast<IDirect3DVolumeTexture9 *>(t)->GetLevelDesc(0, &v))) {
            return TexInfo{0, 0, 0, 0, 0, 0, 0};
        }
        r.format = v.Format, w = v.Width, h = v.Height, d = v.Depth, usage = v.Usage;
    } else {
        return TexInfo{0, 0, 0, 0, 0, 0, 0};
    }
    r.width = w, r.height = h, r.depth = d, r.levels = t->GetLevelCount();
    r.flags = (r.levels > 1 ? 1u : 0u) | (pot(w) ? 2u : 0u) | (pot(h) ? 4u : 0u) | (pot(d) ? 8u : 0u) |
              ((usage & D3DUSAGE_RENDERTARGET) ? 16u : 0u) | ((usage & D3DUSAGE_DEPTHSTENCIL) ? 32u : 0u);
    return r;
}

/* What the proxy keeps of the device's state (the game's raw values). */
struct Shadow {
    DWORD rs[256];
    DWORD tss[kStages][33];
    DWORD ss[kSamplers][14];
    IDirect3DBaseTexture9 *tex[kSamplers];
    TexInfo info[kSamplers];
    bool info_stale[kSamplers];
    ShaderInfo vs, ps;
    Words decl; /* the declaration's elements, two words each */
    uint32_t stride[16], freq[16];
    uint32_t rt[4], rt_ms, ds;
    uint32_t vsb, psb;
};

struct Level {
    std::unordered_map<uint64_t, Words> keys;
    bool dirty = false;
};

/* The job the loader thread hands the main thread. */
enum JobState { JOB_NONE, JOB_PENDING, JOB_RUNNING, JOB_DONE };

class Precompiler;

bool g_enabled;
Device *g_device;
pthread_t g_main_thread;
Shadow g_state;
bool g_changed = true;   /* a recorded state changed since the last draw's key */
bool g_resync;           /* a state block was applied: read the state back before the next key */
bool g_in_scene;
bool g_in_sb_record;     /* between BeginStateBlock and EndStateBlock: the device's state doesn't change */
DWORD g_last_prim;
UINT g_last_up;
uint64_t g_last_hash;
int g_debug = -1; /* BH_SHADER_PRECOMPILE_DEBUG: counts every few seconds, the draws that fail */
unsigned g_draws_seen, g_keys_built;

std::mutex g_mutex; /* everything below */
std::unordered_map<const void *, ShaderInfo> g_shaders; /* the game's shader objects */
std::unordered_map<uint64_t, Words> g_code;            /* bytecode by hash: created, or from the records */
std::unordered_map<const void *, Words> g_decls;
std::unordered_map<DWORD, Words> g_fvf_decls;
std::map<std::string, Level> g_levels;
Level *g_current;
std::string g_current_name;
double g_last_save;

std::mutex g_job_mutex;
std::condition_variable g_job_cv;
std::atomic<int> g_job_state{JOB_NONE};
std::string g_job_level;
Precompiler *g_job;

/* ---- the record files ---- */

std::string record_dir() {
    const char *dir = getenv("BH_SHADER_RECORD_DIR");
    if (dir != nullptr && *dir != '\0') {
        return dir;
    }
    char user[4096];
    bh_user_folder(user, sizeof(user));
    return std::string(user) + "/EIDOS/BIONICLE Heroes/shaders";
}

std::string record_path(const std::string &level) {
    std::string name;
    for (char c : level) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        name += ok ? c : '_';
    }
    return record_dir() + "/" + (name.empty() ? std::string("_") : name) + ".txt";
}

void make_dirs(const std::string &path) {
    for (size_t i = 1; i < path.size(); i++) {
        if (path[i] == '/') {
            mkdir(path.substr(0, i).c_str(), 0755);
        }
    }
    mkdir(path.c_str(), 0755);
}

/* Reads a record file: its states into keys, its shaders into code. Lines whose CRC fails (a torn or damaged
 * file) are left out and counted. Returns false if there is no file or it has another version. */
bool read_record(const std::string &path, std::unordered_map<uint64_t, Words> &keys,
                 std::unordered_map<uint64_t, Words> &code, int *damaged) {
    FILE *f = fopen(path.c_str(), "rb");
    std::string line;
    bool first = true, ok = true;
    int c;

    *damaged = 0;
    if (f == nullptr) {
        return false;
    }
    do {
        c = fgetc(f);
        if (c != '\n' && c != EOF) {
            line += (char)c;
            continue;
        }
        if (first) {
            first = false;
            if (line != kHeader) {
                ok = false;
                break;
            }
        } else if (!line.empty()) {
            size_t star = line.rfind(" *");
            Words w;
            char kind = line[0];
            if (star == std::string::npos ||
                strtoul(line.c_str() + star + 2, nullptr, 16) != crc32(line.data(), star) ||
                (kind != 's' && kind != 'k')) {
                (*damaged)++;
            } else {
                const char *p = line.c_str() + 1;
                const char *end = line.c_str() + star;
                while (p < end) {
                    char *next;
                    unsigned long v = strtoul(p, &next, 16);
                    if (next == p) {
                        break;
                    }
                    w.push_back((uint32_t)v);
                    p = next;
                }
                if (w.empty()) {
                    (*damaged)++;
                } else if (kind == 's') {
                    code.emplace(fnv(w.data(), w.size() * 4), w);
                } else {
                    keys.emplace(fnv(w.data(), w.size() * 4), w);
                }
            }
        }
        line.clear();
    } while (c != EOF);
    fclose(f);
    return ok && !first;
}

void put_line(std::string &out, char kind, const Words &w) {
    std::string line(1, kind);
    char buf[16];
    for (uint32_t v : w) {
        snprintf(buf, sizeof(buf), " %x", v);
        line += buf;
    }
    snprintf(buf, sizeof(buf), " *%08x\n", crc32(line.data(), line.size()));
    out += line;
    out += buf;
}

/* Writes a level's states (merged with the file's) and their shaders: a temporary file, then renamed over. */
void write_record(const std::string &level, const std::unordered_map<uint64_t, Words> &mine,
                  std::unordered_map<uint64_t, Words> code) {
    std::string path = record_path(level), out;
    std::unordered_map<uint64_t, Words> keys;
    int damaged;

    read_record(path, keys, code, &damaged);
    for (const auto &k : mine) {
        keys.emplace(k.first, k.second);
    }
    out = std::string(kHeader) + "\n";
    std::map<uint64_t, bool> shaders;
    for (const auto &k : keys) {
        const Words &w = k.second;
        if (w[0] == KIND_DRAW && w.size() > 4) {
            shaders[w[1] | (uint64_t)w[2] << 32] = true;
            shaders[w[3] | (uint64_t)w[4] << 32] = true;
        }
    }
    for (const auto &s : shaders) {
        auto it = code.find(s.first);
        if (s.first != 0 && it != code.end()) {
            put_line(out, 's', it->second);
        }
    }
    for (const auto &k : keys) {
        put_line(out, 'k', k.second);
    }
    make_dirs(record_dir());
    std::string tmp = path + ".tmp" + std::to_string((long)getpid());
    int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        bh_port_log("shader precompile: can't write %s (%s)", tmp.c_str(), strerror(errno));
        return;
    }
    size_t done = 0;
    while (done < out.size()) {
        ssize_t n = write(fd, out.data() + done, out.size() - done);
        if (n <= 0) {
            break;
        }
        done += (size_t)n;
    }
    fsync(fd);
    close(fd);
    if (done != out.size() || rename(tmp.c_str(), path.c_str()) != 0) {
        bh_port_log("shader precompile: can't write %s (%s)", path.c_str(), strerror(errno));
        unlink(tmp.c_str());
    }
}

/* Saves the level's record if it has new states (a copy taken under the lock, written without it). */
void save_level(const std::string &name) {
    std::unordered_map<uint64_t, Words> keys, code;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_levels.find(name);
        if (it == g_levels.end() || !it->second.dirty) {
            return;
        }
        it->second.dirty = false;
        keys = it->second.keys;
        for (const auto &k : keys) {
            const Words &w = k.second;
            if (w[0] == KIND_DRAW && w.size() > 4) {
                for (int i = 1; i <= 3; i += 2) {
                    auto c = g_code.find(w[i] | (uint64_t)w[i + 1] << 32);
                    if (c != g_code.end()) {
                        code.emplace(c->first, c->second);
                    }
                }
            }
        }
        g_last_save = now_ms();
    }
    write_record(name, keys, code);
}

void save_current() {
    std::string name;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        name = g_current_name;
    }
    if (!name.empty()) {
        save_level(name);
    }
}

/* ---- the recording ---- */

Words decl_words(const D3DVERTEXELEMENT9 *e) {
    Words w;
    for (int i = 0; e != nullptr && i < 64 && e[i].Stream != 0xff; i++) {
        w.push_back(e[i].Stream | (uint32_t)e[i].Offset << 16);
        w.push_back(e[i].Type | (uint32_t)e[i].Method << 8 | (uint32_t)e[i].Usage << 16 |
                    (uint32_t)e[i].UsageIndex << 24);
    }
    return w;
}

Words decl_words(IDirect3DVertexDeclaration9 *decl) {
    D3DVERTEXELEMENT9 e[65];
    UINT n = 0;
    if (decl == nullptr || FAILED(decl->GetDeclaration(nullptr, &n)) || n > 65 ||
        FAILED(decl->GetDeclaration(e, &n))) {
        return Words();
    }
    return decl_words(e);
}

ShaderInfo shader_info(const void *shader) {
    ShaderInfo none = {0, 0, 0, 0};
    if (shader == nullptr) {
        return none;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_shaders.find(shader);
    return it != g_shaders.end() ? it->second : none;
}

template <typename Shader> void note_shader(Shader *shader) {
    UINT size = 0;
    if (shader == nullptr || FAILED(shader->GetFunction(nullptr, &size)) || size < 4) {
        return;
    }
    Words code(size / 4);
    if (FAILED(shader->GetFunction(code.data(), &size))) {
        return;
    }
    ShaderInfo info = analyse(code.data(), code.size());
    std::lock_guard<std::mutex> lock(g_mutex);
    g_shaders[shader] = info;
    g_code.emplace(info.hash, std::move(code));
}

/* Reads the state back from the device (at the start, after Reset, after a state block's Apply). */
void resync(IDirect3DDevice9 *d) {
    Shadow &s = g_state;
    for (int k = 0; k < kNumStates; k++) {
        d->GetRenderState(kStates[k], &s.rs[kStates[k]]);
    }
    for (int i = 0; i < kStages; i++) {
        for (D3DTEXTURESTAGESTATETYPE t : kStageStates) {
            d->GetTextureStageState(i, t, &s.tss[i][t]);
        }
    }
    for (int i = 0; i < kSamplers; i++) {
        for (DWORD t = D3DSAMP_ADDRESSU; t <= D3DSAMP_SRGBTEXTURE; t++) {
            d->GetSamplerState(sampler_api(i), (D3DSAMPLERSTATETYPE)t, &s.ss[i][t]);
        }
        IDirect3DBaseTexture9 *t = nullptr;
        d->GetTexture(sampler_api(i), &t);
        s.tex[i] = t, s.info_stale[i] = true;
        if (t != nullptr) {
            t->Release();
        }
    }
    IDirect3DVertexShader9 *vs = nullptr;
    d->GetVertexShader(&vs);
    s.vs = shader_info(vs);
    if (vs != nullptr) {
        vs->Release();
    }
    IDirect3DPixelShader9 *ps = nullptr;
    d->GetPixelShader(&ps);
    s.ps = shader_info(ps);
    if (ps != nullptr) {
        ps->Release();
    }
    IDirect3DVertexDeclaration9 *decl = nullptr;
    d->GetVertexDeclaration(&decl);
    s.decl = decl_words(decl);
    if (decl != nullptr) {
        decl->Release();
    }
    for (int i = 0; i < 16; i++) {
        IDirect3DVertexBuffer9 *vb = nullptr;
        UINT offset = 0, stride = 0, freq = 1;
        d->GetStreamSource(i, &vb, &offset, &stride);
        d->GetStreamSourceFreq(i, &freq);
        s.stride[i] = stride, s.freq[i] = freq;
        if (vb != nullptr) {
            vb->Release();
        }
    }
    for (int i = 0; i < 4; i++) {
        IDirect3DSurface9 *rt = nullptr;
        D3DSURFACE_DESC desc;
        s.rt[i] = 0;
        if (SUCCEEDED(d->GetRenderTarget(i, &rt)) && rt != nullptr) {
            if (SUCCEEDED(rt->GetDesc(&desc))) {
                s.rt[i] = desc.Format;
                if (i == 0) {
                    s.rt_ms = desc.MultiSampleType;
                }
            }
            rt->Release();
        }
    }
    IDirect3DSurface9 *ds = nullptr;
    D3DSURFACE_DESC desc;
    s.ds = 0;
    if (SUCCEEDED(d->GetDepthStencilSurface(&ds)) && ds != nullptr) {
        if (SUCCEEDED(ds->GetDesc(&desc))) {
            s.ds = desc.Format;
        }
        ds->Release();
    }
    BOOL b[16];
    s.vsb = s.psb = 0;
    if (SUCCEEDED(d->GetVertexShaderConstantB(0, b, 16))) {
        for (int i = 0; i < 16; i++) {
            s.vsb |= b[i] ? 1u << i : 0;
        }
    }
    if (SUCCEEDED(d->GetPixelShaderConstantB(0, b, 16))) {
        for (int i = 0; i < 16; i++) {
            s.psb |= b[i] ? 1u << i : 0;
        }
    }
    g_changed = true;
}

/* The render states of a key: the game's, with those that can't matter (their enable off, no depth buffer, not
 * the primitive they apply to, not used by the shaders) at D3D9's defaults. */
void key_states(const Shadow &s, DWORD prim, DWORD *v) {
    DWORD r[256];
    memcpy(r, s.rs, sizeof(r));
    bool fixed_ps = s.ps.hash == 0, fixed_vs = s.vs.hash == 0;
    bool old_ps = fixed_ps || ((s.ps.version >> 8) & 0xff) < 3;

    if (!r[D3DRS_ALPHABLENDENABLE]) {
        r[D3DRS_SRCBLEND] = D3DBLEND_ONE, r[D3DRS_DESTBLEND] = D3DBLEND_ZERO, r[D3DRS_BLENDOP] = D3DBLENDOP_ADD;
        r[D3DRS_SEPARATEALPHABLENDENABLE] = FALSE;
    }
    if (!r[D3DRS_SEPARATEALPHABLENDENABLE]) {
        r[D3DRS_SRCBLENDALPHA] = D3DBLEND_ONE, r[D3DRS_DESTBLENDALPHA] = D3DBLEND_ZERO;
        r[D3DRS_BLENDOPALPHA] = D3DBLENDOP_ADD;
    }
    if (s.ds == 0) {
        r[D3DRS_ZENABLE] = D3DZB_FALSE, r[D3DRS_STENCILENABLE] = FALSE;
        r[D3DRS_DEPTHBIAS] = 0, r[D3DRS_SLOPESCALEDEPTHBIAS] = 0;
    }
    if (r[D3DRS_ZENABLE] == D3DZB_FALSE) {
        r[D3DRS_ZWRITEENABLE] = FALSE, r[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
    }
    if (!r[D3DRS_STENCILENABLE]) {
        r[D3DRS_STENCILFAIL] = r[D3DRS_STENCILZFAIL] = r[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
        r[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS, r[D3DRS_STENCILMASK] = r[D3DRS_STENCILWRITEMASK] = 0xffffffff;
        r[D3DRS_TWOSIDEDSTENCILMODE] = FALSE;
    }
    if (!r[D3DRS_TWOSIDEDSTENCILMODE]) {
        r[D3DRS_CCW_STENCILFAIL] = r[D3DRS_CCW_STENCILZFAIL] = r[D3DRS_CCW_STENCILPASS] = D3DSTENCILOP_KEEP;
        r[D3DRS_CCW_STENCILFUNC] = D3DCMP_ALWAYS;
    }
    if (!r[D3DRS_ALPHATESTENABLE]) {
        r[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
    }
    if (!r[D3DRS_FOGENABLE] || (!fixed_vs && !old_ps)) {
        r[D3DRS_FOGENABLE] = FALSE, r[D3DRS_FOGTABLEMODE] = D3DFOG_NONE, r[D3DRS_FOGVERTEXMODE] = D3DFOG_NONE;
    }
    if (!fixed_vs && !fixed_ps) {
        r[D3DRS_SPECULARENABLE] = FALSE;
    }
    if (prim != D3DPT_POINTLIST) {
        r[D3DRS_POINTSPRITEENABLE] = FALSE, r[D3DRS_POINTSCALEENABLE] = FALSE;
    }
    if (prim != D3DPT_LINELIST && prim != D3DPT_LINESTRIP) {
        r[D3DRS_ANTIALIASEDLINEENABLE] = FALSE;
    }
    if (s.rt_ms == D3DMULTISAMPLE_NONE) {
        r[D3DRS_MULTISAMPLEANTIALIAS] = TRUE;
    }
    const D3DRENDERSTATETYPE writes[3] = {D3DRS_COLORWRITEENABLE1, D3DRS_COLORWRITEENABLE2,
                                          D3DRS_COLORWRITEENABLE3};
    for (int i = 0; i < 3; i++) {
        if (s.rt[i + 1] == 0) {
            r[writes[i]] = 0xf;
        }
    }
    for (int k = 0; k < kNumStates; k++) {
        v[k] = r[kStates[k]];
    }
}

/* A draw's key (the layout precompile_draw reads):
 *   1, vs hash (2 words), ps hash (2), primitive type, 4 render target formats, depth format, multisample type,
 *   vs and ps bool constants, the element count and the elements (2 words each), the streams' mask and per
 *   stream its stride and frequency, the kNumStates render states, the fixed-function stage count and per
 *   stage 7 words, the sampler count and per sampler 4 words (index, texture type, format, usage and fetch4).
 * The samplers the draw uses get records of their own (samplers: KIND_SAMPLER, texture type, format, width,
 * height, depth, levels, usage, address modes, filters, LOD bias, max mip level): neither DXVK's pipelines nor
 * lavapipe's shader variants depend on them, only lavapipe's sampling functions, which all shaders share and
 * which it compiles per texture layout (format, size and levels: lp_texture_handle_state) and sampler state when
 * a pixel first samples it. */
void build_key(DWORD prim, UINT up_stride, Words &w, std::vector<Words> &samplers) {
    Shadow &s = g_state;
    uint32_t streams = 0, ff_mask = 0;
    DWORD v[kNumStates];

    w.clear();
    w.push_back(KIND_DRAW);
    w.push_back((uint32_t)s.vs.hash), w.push_back((uint32_t)(s.vs.hash >> 32));
    w.push_back((uint32_t)s.ps.hash), w.push_back((uint32_t)(s.ps.hash >> 32));
    w.push_back(prim);
    for (int i = 0; i < 4; i++) {
        w.push_back(s.rt[i]);
    }
    w.push_back(s.ds), w.push_back(s.rt_ms);
    w.push_back(s.vsb & s.vs.bools), w.push_back(s.psb & s.ps.bools);
    w.push_back((uint32_t)(s.decl.size() / 2));
    w.insert(w.end(), s.decl.begin(), s.decl.end());
    for (size_t i = 0; i < s.decl.size(); i += 2) {
        streams |= 1u << ((s.decl[i] & 0xffff) & 15);
    }
    w.push_back(streams);
    for (int i = 0; i < 16; i++) {
        if (streams & (1u << i)) {
            w.push_back(i == 0 && up_stride != 0 ? up_stride : s.stride[i]);
            w.push_back(s.freq[i]);
        }
    }
    key_states(s, prim, v);
    w.insert(w.end(), v, v + kNumStates);
    if (s.ps.hash == 0) {
        int n = 0;
        while (n < kStages && s.tss[n][D3DTSS_COLOROP] != D3DTOP_DISABLE) {
            n++;
        }
        w.push_back(n);
        for (int i = 0; i < n; i++) {
            const DWORD *t = s.tss[i];
            w.push_back((t[D3DTSS_COLOROP] & 0xff) | (t[D3DTSS_ALPHAOP] & 0xff) << 8 | (t[D3DTSS_RESULTARG] & 0xff) << 16 |
                        ((t[D3DTSS_TEXTURETRANSFORMFLAGS] & D3DTTFF_PROJECTED) ? 1u << 24 : 0));
            w.push_back(t[D3DTSS_COLORARG0]), w.push_back(t[D3DTSS_COLORARG1]), w.push_back(t[D3DTSS_COLORARG2]);
            w.push_back(t[D3DTSS_ALPHAARG0]), w.push_back(t[D3DTSS_ALPHAARG1]), w.push_back(t[D3DTSS_ALPHAARG2]);
        }
        ff_mask = (1u << n) - 1;
    } else {
        w.push_back(0);
    }
    uint32_t used = (s.ps.hash != 0 ? s.ps.samplers : ff_mask) & 0xffff;
    if (s.vs.hash != 0) {
        used |= (s.vs.samplers & 0xf) << 16;
    }
    size_t count_at = w.size();
    w.push_back(0);
    samplers.clear();
    for (int i = 0; i < kSamplers; i++) {
        if (!(used & (1u << i))) {
            continue;
        }
        if (s.info_stale[i]) {
            s.info[i] = tex_info(s.tex[i]);
            s.info_stale[i] = false;
        }
        const TexInfo &t = s.info[i];
        const DWORD *ss = s.ss[i];
        w[count_at]++;
        w.push_back(i), w.push_back(t.type), w.push_back(t.format);
        w.push_back((t.flags & 0x30) | (t.type != 0 && ss[D3DSAMP_MIPMAPLODBIAS] == kFetch4 ? 0x100u : 0));
        if (t.type == 0 || i >= 16) {
            continue;
        }
        /* the sampler's own record: lavapipe compiles a sampling function per texture shape and sampler state */
        bool aniso = ss[D3DSAMP_MAGFILTER] == D3DTEXF_ANISOTROPIC || ss[D3DSAMP_MINFILTER] == D3DTEXF_ANISOTROPIC;
        samplers.push_back(Words{KIND_SAMPLER, t.type, t.format, t.width, t.height, t.depth, t.levels, t.flags & 0x30,
                                 (ss[D3DSAMP_ADDRESSU] & 0xff) | (ss[D3DSAMP_ADDRESSV] & 0xff) << 8 |
                                     (ss[D3DSAMP_ADDRESSW] & 0xff) << 16 | (ss[D3DSAMP_SRGBTEXTURE] ? 1u << 24 : 0),
                                 (ss[D3DSAMP_MAGFILTER] & 0xff) | (ss[D3DSAMP_MINFILTER] & 0xff) << 8 |
                                     (ss[D3DSAMP_MIPFILTER] & 0xff) << 16 |
                                     (aniso ? (ss[D3DSAMP_MAXANISOTROPY] & 0xff) : 1u) << 24,
                                 ss[D3DSAMP_MIPMAPLODBIAS], ss[D3DSAMP_MAXMIPLEVEL]});
    }
}

void add_key(const Words &w) {
    uint64_t h = fnv(w.data(), w.size() * 4);
    if (h == g_last_hash || g_current->keys.size() >= kMaxRecords) {
        return;
    }
    g_last_hash = h;
    if (g_current->keys.emplace(h, w).second) {
        g_current->dirty = true;
    }
}


void record_draw(DWORD prim, UINT up_stride) {
    static Words w;
    static std::vector<Words> samplers;
    g_draws_seen++;
    if (g_in_sb_record) {
        return;
    }
    if (g_resync) {
        g_resync = false;
        resync(g_device->real);
    }
    if (!g_changed && prim == g_last_prim && up_stride == g_last_up) {
        return;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_current == nullptr) {
        return;
    }
    g_changed = false, g_last_prim = prim, g_last_up = up_stride;
    g_keys_built++;
    build_key(prim, up_stride, w, samplers);
    add_key(w);
    for (const Words &sw : samplers) {
        if (g_current->keys.size() < kMaxRecords && g_current->keys.emplace(fnv(sw.data(), sw.size() * 4), sw).second) {
            g_current->dirty = true;
        }
    }
}

/* ---- the precompile ---- */

typedef unsigned int (*WaitFn)(IDirect3DDevice9 *device, unsigned int timeout_ms);

/* Our own shaders for the samplers' pass: the position through to oPos and t0; t0 sampled from s0 (2D, cube or
 * volume, D3DSTT_* in the dcl token). */
const DWORD kSampleVS[] = {0xfffe0200, 0x0200001f, 0x80000000, 0x900f0000, 0x02000001, 0xc00f0000,
                           0x90e40000, 0x02000001, 0xe00f0000, 0x90e40000, 0x0000ffff};
const DWORD kSamplePSDcl[3] = {0x90000000, 0x98000000, 0xa0000000};

class Precompiler {
public:
    explicit Precompiler(const std::string &level) : level_(level), d_(g_device->real) {}
    ~Precompiler() { release(); }
    /* Works for about budget_ms; true when it is all done. */
    bool step(double budget_ms);

private:
    enum Phase { LOAD, PASS1, SAMPLES, BLITS, FLUSH1, WAIT, PASS2, FLUSH2, DONE };

    void load();
    void flush();
    void draw(const Words &w, bool second);
    void sample(const Words &w);
    void blit(const Words &w);
    IDirect3DSurface9 *target(uint32_t format, uint32_t ms, bool depth, uint32_t copy = 0);
    IDirect3DSurface9 *surface(uint32_t format, uint32_t usage, uint32_t ms, uint32_t copy = 0);
    IDirect3DBaseTexture9 *texture(uint32_t type, uint32_t format, uint32_t flags);
    IDirect3DBaseTexture9 *texture(uint32_t type, uint32_t format, UINT w, UINT h, UINT depth, UINT levels,
                                   uint32_t usage_flags);
    IDirect3DVertexShader9 *vertex_shader(uint64_t hash);
    IDirect3DPixelShader9 *pixel_shader(uint64_t hash);
    IDirect3DVertexDeclaration9 *declaration(const Words &elements);
    void release();

    std::string level_;
    IDirect3DDevice9 *d_;
    Phase phase_ = LOAD;
    size_t index_ = 0;
    int since_flush_ = 0;
    std::vector<Words> draws_, blits_, samples_;
    std::unordered_map<uint64_t, Words> code_;
    std::map<uint64_t, IDirect3DVertexShader9 *> vs_;
    std::map<uint64_t, IDirect3DPixelShader9 *> ps_;
    std::map<Words, IDirect3DVertexDeclaration9 *> decls_;
    std::map<std::array<uint32_t, 3>, IDirect3DSurface9 *> targets_;
    std::map<std::array<uint32_t, 7>, IDirect3DBaseTexture9 *> textures_;
    IDirect3DVertexBuffer9 *vb_ = nullptr, *sample_vb_ = nullptr;
    IDirect3DVertexShader9 *sample_vs_ = nullptr;
    IDirect3DPixelShader9 *sample_ps_[3] = {};
    IDirect3DVertexDeclaration9 *sample_decl_ = nullptr;
    double start_ = 0, pass1_ = 0, wait_ = 0, pass2_ = 0;
    int drawn_ = 0, no_code_ = 0, no_target_ = 0, no_input_ = 0, failed_ = 0, bad_ = 0, damaged_ = 0;

    void fail(const char *what) {
        failed_++;
        if (g_debug > 0) {
            bh_port_log("shader precompile (debug): %s failed", what);
        }
    }
    int sampled_ = 0, blitted_ = 0, shaders_ = 0;
    bool found_ = false;
};

void Precompiler::load() {
    std::unordered_map<uint64_t, Words> keys;
    found_ = read_record(record_path(level_), keys, code_, &damaged_);
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        Level &lv = g_levels[level_];
        for (const auto &k : keys) {
            lv.keys.emplace(k.first, k.second);
        }
        for (const auto &c : code_) {
            g_code.emplace(c.first, c.second);
        }
        for (const auto &k : lv.keys) {
            const Words &w = k.second;
            if (w.empty()) {
                continue;
            }
            if (w[0] == KIND_DRAW) {
                draws_.push_back(w);
                for (int i = 1; i + 1 < 5 && w.size() > 4; i += 2) {
                    uint64_t h = w[i] | (uint64_t)w[i + 1] << 32;
                    auto c = g_code.find(h);
                    if (h != 0 && c != g_code.end()) {
                        code_.emplace(h, c->second);
                    }
                }
            } else if (w[0] == KIND_BLIT) {
                blits_.push_back(w);
            } else if (w[0] == KIND_SAMPLER && w.size() == 12) {
                samples_.push_back(Words(w.begin() + 1, w.end()));
            }
        }
    }
}

void Precompiler::flush() {
    IDirect3DQuery9 *q = nullptr;
    since_flush_ = 0;
    if (FAILED(d_->CreateQuery(D3DQUERYTYPE_EVENT, &q)) || q == nullptr) {
        return;
    }
    q->Issue(D3DISSUE_END);
    double t0 = now_ms();
    while (q->GetData(nullptr, 0, D3DGETDATA_FLUSH) == S_FALSE && now_ms() - t0 < 60000) {
        usleep(200);
    }
    q->Release();
}

IDirect3DSurface9 *Precompiler::target(uint32_t format, uint32_t ms, bool depth, uint32_t copy) {
    std::array<uint32_t, 3> k = {format, ms, (depth ? 1u : 0u) | copy << 2};
    auto it = targets_.find(k);
    if (it != targets_.end()) {
        return it->second;
    }
    IDirect3DSurface9 *s = nullptr;
    HRESULT hr = depth ? d_->CreateDepthStencilSurface(8, 8, (D3DFORMAT)format, (D3DMULTISAMPLE_TYPE)ms, 0, FALSE,
                                                       &s, nullptr)
                       : d_->CreateRenderTarget(8, 8, (D3DFORMAT)format, (D3DMULTISAMPLE_TYPE)ms, 0, FALSE, &s,
                                                nullptr);
    if (FAILED(hr) && ms == 0) {
        /* a format only a texture can be (the game's render textures) */
        IDirect3DTexture9 *t = nullptr;
        s = nullptr;
        if (SUCCEEDED(d_->CreateTexture(8, 8, 1, depth ? D3DUSAGE_DEPTHSTENCIL : D3DUSAGE_RENDERTARGET,
                                        (D3DFORMAT)format, D3DPOOL_DEFAULT, &t, nullptr))) {
            t->GetSurfaceLevel(0, &s);
            t->Release();
        }
    } else if (FAILED(hr)) {
        s = nullptr;
    }
    targets_[k] = s;
    return s;
}

/* copy: a second surface of the same kind (a blit's destination: DXVK refuses a blit onto its own source) */
IDirect3DSurface9 *Precompiler::surface(uint32_t format, uint32_t usage, uint32_t ms, uint32_t copy) {
    if (usage & D3DUSAGE_DEPTHSTENCIL) {
        return target(format, ms, true, copy);
    }
    if (usage & D3DUSAGE_RENDERTARGET) {
        return target(format, ms, false, copy);
    }
    std::array<uint32_t, 3> k = {format, ms, 2 | copy << 2};
    auto it = targets_.find(k);
    if (it != targets_.end()) {
        return it->second;
    }
    IDirect3DSurface9 *s = nullptr;
    if (FAILED(d_->CreateOffscreenPlainSurface(8, 8, (D3DFORMAT)format, D3DPOOL_DEFAULT, &s, nullptr))) {
        s = nullptr;
    }
    targets_[k] = s;
    return s;
}

IDirect3DBaseTexture9 *Precompiler::texture(uint32_t type, uint32_t format, uint32_t flags) {
    return texture(type, format, 8, 8, 8, 2, flags & 0x30);
}

IDirect3DBaseTexture9 *Precompiler::texture(uint32_t type, uint32_t format, UINT w, UINT h, UINT depth, UINT levels,
                                            uint32_t usage_flags) {
    std::array<uint32_t, 7> k = {type, format, w, h, depth, levels, usage_flags};
    auto it = textures_.find(k);
    if (it != textures_.end()) {
        return it->second;
    }
    DWORD usage = (usage_flags & 16) ? D3DUSAGE_RENDERTARGET : (usage_flags & 32) ? D3DUSAGE_DEPTHSTENCIL : 0;
    if (w == 0 || h == 0 || depth == 0 || w > 4096 || h > 4096 || depth > 512 || levels == 0 || levels > 14) {
        textures_[k] = nullptr;
        return nullptr;
    }
    IDirect3DBaseTexture9 *t = nullptr;
    HRESULT hr = E_FAIL;
    if (type == D3DRTYPE_TEXTURE) {
        IDirect3DTexture9 *t2 = nullptr;
        hr = d_->CreateTexture(w, h, levels, usage, (D3DFORMAT)format, D3DPOOL_DEFAULT, &t2, nullptr);
        t = t2;
    } else if (type == D3DRTYPE_CUBETEXTURE) {
        IDirect3DCubeTexture9 *t2 = nullptr;
        hr = d_->CreateCubeTexture(w, levels, usage, (D3DFORMAT)format, D3DPOOL_DEFAULT, &t2, nullptr);
        t = t2;
    } else if (type == D3DRTYPE_VOLUMETEXTURE) {
        IDirect3DVolumeTexture9 *t2 = nullptr;
        hr = d_->CreateVolumeTexture(w, h, depth, levels, usage, (D3DFORMAT)format, D3DPOOL_DEFAULT, &t2, nullptr);
        t = t2;
    }
    if (FAILED(hr)) {
        t = nullptr;
    }
    textures_[k] = t;
    return t;
}

IDirect3DVertexShader9 *Precompiler::vertex_shader(uint64_t hash) {
    auto it = vs_.find(hash);
    if (it != vs_.end()) {
        return it->second;
    }
    IDirect3DVertexShader9 *s = nullptr;
    auto c = code_.find(hash);
    if (c == code_.end() || FAILED(d_->CreateVertexShader(c->second.data(), &s))) {
        s = nullptr;
    } else {
        shaders_++;
    }
    vs_[hash] = s;
    return s;
}

IDirect3DPixelShader9 *Precompiler::pixel_shader(uint64_t hash) {
    auto it = ps_.find(hash);
    if (it != ps_.end()) {
        return it->second;
    }
    IDirect3DPixelShader9 *s = nullptr;
    auto c = code_.find(hash);
    if (c == code_.end() || FAILED(d_->CreatePixelShader(c->second.data(), &s))) {
        s = nullptr;
    } else {
        shaders_++;
    }
    ps_[hash] = s;
    return s;
}

IDirect3DVertexDeclaration9 *Precompiler::declaration(const Words &e) {
    auto it = decls_.find(e);
    if (it != decls_.end()) {
        return it->second;
    }
    std::vector<D3DVERTEXELEMENT9> el;
    for (size_t i = 0; i + 1 < e.size(); i += 2) {
        D3DVERTEXELEMENT9 x;
        x.Stream = (WORD)(e[i] & 0xffff), x.Offset = (WORD)(e[i] >> 16);
        x.Type = (BYTE)e[i + 1], x.Method = (BYTE)(e[i + 1] >> 8);
        x.Usage = (BYTE)(e[i + 1] >> 16), x.UsageIndex = (BYTE)(e[i + 1] >> 24);
        el.push_back(x);
    }
    D3DVERTEXELEMENT9 end = D3DDECL_END();
    el.push_back(end);
    IDirect3DVertexDeclaration9 *decl = nullptr;
    if (FAILED(d_->CreateVertexDeclaration(el.data(), &decl))) {
        decl = nullptr;
    }
    decls_[e] = decl;
    return decl;
}

void Precompiler::draw(const Words &w, bool second) {
    /* the layout build_key writes */
    size_t i = 15;
    if (w.size() < 15 || i + 2 * (size_t)w[14] >= w.size()) {
        bad_ += second ? 0 : 1;
        return;
    }
    uint64_t vs = w[1] | (uint64_t)w[2] << 32, ps = w[3] | (uint64_t)w[4] << 32;
    DWORD prim = w[5];
    Words elements(w.begin() + 15, w.begin() + 15 + 2 * w[14]);
    i += 2 * w[14];
    uint32_t streams = w[i++];
    std::vector<std::pair<int, std::pair<uint32_t, uint32_t>>> st;
    for (int s = 0; s < 16; s++) {
        if ((streams & (1u << s)) && i + 2 <= w.size()) {
            st.push_back({s, {w[i], w[i + 1]}});
            i += 2;
        }
    }
    if (i + kNumStates + 1 > w.size()) {
        bad_ += second ? 0 : 1;
        return;
    }
    const uint32_t *rs = &w[i];
    i += kNumStates;
    uint32_t stages = w[i++];
    if (stages > kStages || i + 7 * stages + 1 > w.size()) {
        bad_ += second ? 0 : 1;
        return;
    }
    const uint32_t *ff = &w[i];
    i += 7 * stages;
    uint32_t samplers = w[i++];
    if (i + 4 * (size_t)samplers > w.size()) {
        bad_ += second ? 0 : 1;
        return;
    }
    const uint32_t *sm = &w[i];

    IDirect3DVertexShader9 *vso = vs != 0 ? vertex_shader(vs) : nullptr;
    IDirect3DPixelShader9 *pso = ps != 0 ? pixel_shader(ps) : nullptr;
    if ((vs != 0 && vso == nullptr) || (ps != 0 && pso == nullptr)) {
        no_code_ += second ? 0 : 1;
        return;
    }
    IDirect3DSurface9 *rt[4] = {}, *ds = nullptr;
    for (int k = 0; k < 4; k++) {
        if (w[6 + k] != 0 && (rt[k] = target(w[6 + k], w[11], false)) == nullptr) {
            no_target_ += second ? 0 : 1;
            return;
        }
    }
    if (rt[0] == nullptr || (w[10] != 0 && (ds = target(w[10], w[11], true)) == nullptr)) {
        no_target_ += second ? 0 : 1;
        return;
    }
    IDirect3DVertexDeclaration9 *decl = declaration(elements);
    if (decl == nullptr) {
        no_input_ += second ? 0 : 1;
        return;
    }
    for (const auto &s : st) {
        if (s.second.first > kVertexStride) {
            no_input_ += second ? 0 : 1;
            return;
        }
    }
    if (vb_ == nullptr) {
        void *p = nullptr;
        if (FAILED(d_->CreateVertexBuffer(3 * kVertexStride, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &vb_, nullptr))) {
            vb_ = nullptr;
            no_input_ += second ? 0 : 1;
            return;
        }
        if (SUCCEEDED(vb_->Lock(0, 0, &p, 0))) {
            memset(p, 0, 3 * kVertexStride);
            vb_->Unlock();
        }
    }

    for (int k = 0; k < 4; k++) {
        d_->SetRenderTarget(k, rt[k]);
    }
    d_->SetDepthStencilSurface(ds);
    d_->SetVertexShader(vso);
    d_->SetPixelShader(pso);
    d_->SetVertexDeclaration(decl);
    for (const auto &s : st) {
        d_->SetStreamSource(s.first, vb_, 0, s.second.first);
        d_->SetStreamSourceFreq(s.first, s.second.second);
    }
    for (int k = 0; k < kNumStates; k++) {
        d_->SetRenderState(kStates[k], rs[k]);
    }
    for (uint32_t k = 0; k < stages; k++) {
        const uint32_t *t = ff + 7 * k;
        d_->SetTextureStageState(k, D3DTSS_COLOROP, t[0] & 0xff);
        d_->SetTextureStageState(k, D3DTSS_ALPHAOP, (t[0] >> 8) & 0xff);
        d_->SetTextureStageState(k, D3DTSS_RESULTARG, (t[0] >> 16) & 0xff);
        d_->SetTextureStageState(k, D3DTSS_TEXTURETRANSFORMFLAGS, (t[0] >> 24) ? D3DTTFF_PROJECTED : 0);
        d_->SetTextureStageState(k, D3DTSS_COLORARG0, t[1]);
        d_->SetTextureStageState(k, D3DTSS_COLORARG1, t[2]);
        d_->SetTextureStageState(k, D3DTSS_COLORARG2, t[3]);
        d_->SetTextureStageState(k, D3DTSS_ALPHAARG0, t[4]);
        d_->SetTextureStageState(k, D3DTSS_ALPHAARG1, t[5]);
        d_->SetTextureStageState(k, D3DTSS_ALPHAARG2, t[6]);
    }
    if (vs == 0 || ps == 0) {
        if (stages < kStages) {
            d_->SetTextureStageState(stages, D3DTSS_COLOROP, D3DTOP_DISABLE);
            d_->SetTextureStageState(stages, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
    }
    BOOL b[16];
    for (int k = 0; k < 16; k++) {
        b[k] = (w[12] >> k) & 1;
    }
    d_->SetVertexShaderConstantB(0, b, 16);
    for (int k = 0; k < 16; k++) {
        b[k] = (w[13] >> k) & 1;
    }
    d_->SetPixelShaderConstantB(0, b, 16);
    for (uint32_t k = 0; k < samplers; k++) {
        const uint32_t *s = sm + 4 * k;
        if (s[0] >= (uint32_t)kSamplers) {
            continue;
        }
        DWORD stage = sampler_api((int)s[0]);
        /* any shape of the format: only the sampling functions depend on it (the samplers' pass) */
        IDirect3DBaseTexture9 *t = s[1] != 0 ? texture(s[1], s[2], 0x0f | (s[3] & 0x30)) : nullptr;
        if (s[1] != 0 && t == nullptr) {
            no_target_ += second ? 0 : 1;
            return;
        }
        d_->SetTexture(stage, t);
        d_->SetSamplerState(stage, D3DSAMP_MIPMAPLODBIAS, (s[3] & 0x100) ? kFetch4 : 0);
    }
    if (FAILED(d_->DrawPrimitive((D3DPRIMITIVETYPE)prim, 0, 1))) {
        if (!second) {
            failed_++;
            if (g_debug > 0) {
                bh_port_log("shader precompile (debug): draw failed: prim %u, vs %08x%08x ps %08x%08x, rt %x ds %x, %u "
                            "elements, %u samplers", prim, w[2], w[1], w[4], w[3], w[6], w[10], w[14], samplers);
            }
        }
        return;
    }
    drawn_ += second ? 0 : 1;
    since_flush_++;
}

void Precompiler::sample(const Words &s) {
    /* s: texture type, format, width, height, depth, levels, usage, address modes, filters, LOD bias, max mip level */
    int kind = s[0] == D3DRTYPE_CUBETEXTURE ? 1 : s[0] == D3DRTYPE_VOLUMETEXTURE ? 2 : 0;
    if (sample_vs_ == nullptr) {
        const float tri[12] = {-1, -1, 0.5f, 1, -1, 3, 0.5f, 1, 3, -1, 0.5f, 1};
        D3DVERTEXELEMENT9 el[2] = {{0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
                                   D3DDECL_END()};
        void *p = nullptr;
        if (FAILED(d_->CreateVertexShader(kSampleVS, &sample_vs_)) ||
            FAILED(d_->CreateVertexDeclaration(el, &sample_decl_)) ||
            FAILED(d_->CreateVertexBuffer(sizeof(tri), D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &sample_vb_, nullptr)) ||
            FAILED(sample_vb_->Lock(0, 0, &p, 0))) {
            fail("the samplers' pass's resources");
            return;
        }
        memcpy(p, tri, sizeof(tri));
        sample_vb_->Unlock();
    }
    if (sample_ps_[kind] == nullptr) {
        const DWORD ps[] = {0xffff0200, 0x0200001f, 0x80000000, 0xb00f0000, 0x0200001f, kSamplePSDcl[kind],
                            0xa00f0800, 0x03000042, 0x800f0000, 0xb0e40000, 0xa0e40800, 0x02000001,
                            0x800f0800, 0x80e40000, 0x0000ffff};
        if (FAILED(d_->CreatePixelShader(ps, &sample_ps_[kind]))) {
            sample_ps_[kind] = nullptr;
            fail("the samplers' pass's pixel shader");
            return;
        }
    }
    IDirect3DBaseTexture9 *t = texture(s[0], s[1], s[2], s[3], s[4], s[5], s[6]);
    IDirect3DSurface9 *rt = target(D3DFMT_A8R8G8B8, 0, false);
    if (t == nullptr || rt == nullptr) {
        no_target_++;
        return;
    }
    d_->SetRenderTarget(0, rt);
    for (int k = 1; k < 4; k++) {
        d_->SetRenderTarget(k, nullptr);
    }
    d_->SetDepthStencilSurface(nullptr);
    d_->SetVertexShader(sample_vs_);
    d_->SetPixelShader(sample_ps_[kind]);
    d_->SetVertexDeclaration(sample_decl_);
    d_->SetStreamSource(0, sample_vb_, 0, 16);
    d_->SetStreamSourceFreq(0, 1);
    const std::pair<D3DRENDERSTATETYPE, DWORD> states[] = {
        {D3DRS_ZENABLE, D3DZB_FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
        {D3DRS_ALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE},
        {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_COLORWRITEENABLE, 0xf}, {D3DRS_FOGENABLE, FALSE},
        {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_CLIPPLANEENABLE, 0},
        {D3DRS_DEPTHBIAS, 0}, {D3DRS_SLOPESCALEDEPTHBIAS, 0},
    };
    for (const auto &rs : states) {
        d_->SetRenderState(rs.first, rs.second);
    }
    d_->SetTexture(0, t);
    d_->SetSamplerState(0, D3DSAMP_ADDRESSU, s[7] & 0xff);
    d_->SetSamplerState(0, D3DSAMP_ADDRESSV, (s[7] >> 8) & 0xff);
    d_->SetSamplerState(0, D3DSAMP_ADDRESSW, (s[7] >> 16) & 0xff);
    d_->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, (s[7] >> 24) & 1);
    d_->SetSamplerState(0, D3DSAMP_MAGFILTER, s[8] & 0xff);
    d_->SetSamplerState(0, D3DSAMP_MINFILTER, (s[8] >> 8) & 0xff);
    d_->SetSamplerState(0, D3DSAMP_MIPFILTER, (s[8] >> 16) & 0xff);
    d_->SetSamplerState(0, D3DSAMP_MAXANISOTROPY, (s[8] >> 24) & 0xff);
    d_->SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, s[9]);
    d_->SetSamplerState(0, D3DSAMP_MAXMIPLEVEL, s[10]);
    if (SUCCEEDED(d_->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 1))) {
        sampled_++;
        since_flush_++;
    } else {
        fail("a sampler's draw");
    }
}

void Precompiler::blit(const Words &w) {
    /* KIND_BLIT, source format, destination format, filter, scaled, source and destination multisample type,
     * source and destination usage (render target or depth) */
    if (w.size() < 9) {
        bad_++;
        return;
    }
    bool same = w[1] == w[2] && w[5] == w[6] && w[7] == w[8];
    IDirect3DSurface9 *src = surface(w[1], w[7], w[5]), *dst = surface(w[2], w[8], w[6], same ? 1 : 0);
    if (src == nullptr || dst == nullptr) {
        no_target_++;
        return;
    }
    RECT from = {0, 0, 8, 8}, to = {0, 0, w[4] ? 4 : 8, w[4] ? 4 : 8};
    if (SUCCEEDED(d_->StretchRect(src, &from, dst, &to, (D3DTEXTUREFILTERTYPE)w[3]))) {
        blitted_++;
        since_flush_++;
    } else {
        fail("a blit");
    }
}

void Precompiler::release() {
    for (auto &x : vs_) {
        if (x.second != nullptr) {
            x.second->Release();
        }
    }
    for (auto &x : ps_) {
        if (x.second != nullptr) {
            x.second->Release();
        }
    }
    for (auto &x : decls_) {
        if (x.second != nullptr) {
            x.second->Release();
        }
    }
    for (auto &x : targets_) {
        if (x.second != nullptr) {
            x.second->Release();
        }
    }
    for (auto &x : textures_) {
        if (x.second != nullptr) {
            x.second->Release();
        }
    }
    IUnknown *others[] = {vb_, sample_vb_, sample_vs_, sample_ps_[0], sample_ps_[1], sample_ps_[2], sample_decl_};
    for (IUnknown *x : others) {
        if (x != nullptr) {
            x->Release();
        }
    }
    vs_.clear(), ps_.clear(), decls_.clear(), targets_.clear(), textures_.clear();
    vb_ = sample_vb_ = nullptr, sample_vs_ = nullptr, sample_decl_ = nullptr;
    sample_ps_[0] = sample_ps_[1] = sample_ps_[2] = nullptr;
}

bool Precompiler::step(double budget_ms) {
    double t0 = now_ms();

    if (phase_ == LOAD) {
        start_ = t0;
        load();
        if (draws_.empty() && blits_.empty()) {
            if (found_) {
                bh_port_log("shader precompile: %s: the record has no states (%d damaged lines)", level_.c_str(),
                            damaged_);
            } else {
                bh_port_log("shader precompile: no record of %s yet: its states are recorded from here on",
                            level_.c_str());
            }
            phase_ = DONE;
            return true;
        }
        phase_ = PASS1;
    }

    /* Keep the device's state: a state block for everything but the render targets and the depth buffer. */
    IDirect3DStateBlock9 *saved = nullptr;
    IDirect3DSurface9 *saved_rt[4] = {}, *saved_ds = nullptr;
    if (FAILED(d_->CreateStateBlock(D3DSBT_ALL, &saved))) {
        saved = nullptr;
    }
    for (int k = 0; k < 4; k++) {
        if (FAILED(d_->GetRenderTarget(k, &saved_rt[k]))) {
            saved_rt[k] = nullptr;
        }
    }
    if (FAILED(d_->GetDepthStencilSurface(&saved_ds))) {
        saved_ds = nullptr;
    }
    bool began = !g_in_scene && SUCCEEDED(d_->BeginScene());

    while (phase_ != DONE && now_ms() - t0 < budget_ms) {
        switch (phase_) {
        case PASS1:
        case PASS2:
            if (index_ < draws_.size()) {
                draw(draws_[index_++], phase_ == PASS2);
            } else {
                phase_ = phase_ == PASS1 ? SAMPLES : FLUSH2;
                index_ = 0;
            }
            break;
        case SAMPLES:
            if (index_ < samples_.size()) {
                sample(samples_[index_++]);
            } else {
                phase_ = BLITS;
                index_ = 0;
            }
            break;
        case BLITS:
            if (index_ < blits_.size()) {
                blit(blits_[index_++]);
            } else {
                phase_ = FLUSH1;
                index_ = 0;
            }
            break;
        case FLUSH1:
            flush();
            pass1_ = now_ms() - start_;
            phase_ = WAIT;
            break;
        case WAIT: {
            /* DXVK's workers build the optimized pipelines the first draws queued; the second pass then draws
             * with those (lavapipe compiles their variants anew). */
            double w0 = now_ms();
            static WaitFn wait = (WaitFn)dlsym(RTLD_DEFAULT, "DXVK_D3D9WaitForPipelineWorkers");
            if (wait != nullptr) {
                wait(d_, 10000);
            }
            wait_ = now_ms() - w0;
            phase_ = PASS2;
            break;
        }
        case FLUSH2:
            flush();
            pass2_ = now_ms() - start_ - pass1_ - wait_;
            phase_ = DONE;
            break;
        default:
            phase_ = DONE;
            break;
        }
        if (since_flush_ >= 1) {
            /* lavapipe compiles at the draw: one at a time keeps the slices near the budget */
            flush();
        }
    }
    if (phase_ != DONE && since_flush_ > 0) {
        flush();
    }

    if (began) {
        d_->EndScene();
    }
    for (int k = 0; k < 4; k++) {
        d_->SetRenderTarget(k, saved_rt[k]);
        if (saved_rt[k] != nullptr) {
            saved_rt[k]->Release();
        }
    }
    d_->SetDepthStencilSurface(saved_ds);
    if (saved_ds != nullptr) {
        saved_ds->Release();
    }
    if (saved != nullptr) {
        saved->Apply();
        saved->Release();
    }

    if (phase_ != DONE) {
        return false;
    }
    release();
    bh_port_log("shader precompile: %s: %d states (%d shaders, %d samplers, %d blits) in %.0f ms (first pass %.0f ms, "
                "DXVK's workers %.0f ms, second pass %.0f ms); not reproduced: %d (%d without shader code, %d "
                "targets or textures, %d vertex input, %d draw errors, %d malformed, %d damaged lines)",
                level_.c_str(), drawn_, shaders_, sampled_, blitted_, now_ms() - start_, pass1_, wait_, pass2_,
                no_code_ + no_target_ + no_input_ + failed_ + bad_, no_code_, no_target_, no_input_, failed_, bad_,
                damaged_);
    return true;
}

/* The main thread, before each Present: the slices of a job the loader thread handed over, and the records'
 * saves while new states come. */
void main_thread_work() {
    if (g_job_state.load() == JOB_PENDING || g_job_state.load() == JOB_RUNNING) {
        if (g_job_state.load() == JOB_PENDING) {
            std::lock_guard<std::mutex> lock(g_job_mutex);
            if (g_job_state.load() == JOB_PENDING) {
                g_job = new Precompiler(g_job_level);
                g_job_state = JOB_RUNNING;
            }
        }
        if (g_job_state.load() == JOB_RUNNING && g_job->step(100)) {
            std::lock_guard<std::mutex> lock(g_job_mutex);
            delete g_job;
            g_job = nullptr;
            g_job_state = JOB_DONE;
            g_job_cv.notify_all();
        }
    }
    bool due;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        due = g_current != nullptr && g_current->dirty && now_ms() - g_last_save > 5000;
        static double last_debug;
        if (g_debug && now_ms() - last_debug > 5000) {
            last_debug = now_ms();
            bh_port_log("shader precompile (debug): level %s, %u draws, %u keys built, %zu records%s, in sb %d",
                        g_current_name.c_str(), g_draws_seen, g_keys_built,
                        g_current != nullptr ? g_current->keys.size() : (size_t)0,
                        g_current != nullptr && g_current->dirty ? " (new)" : "", (int)g_in_sb_record);
        }
    }
    if (due) {
        save_current();
    }
}

void at_exit() {
    save_current();
}

} // namespace

/* ---- the proxy's own methods ---- */

HRESULT STDMETHODCALLTYPE Device::QueryInterface(REFIID riid, void **out) {
    if (out != nullptr && (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DDevice9))) {
        AddRef();
        *out = this;
        return S_OK;
    }
    return real->QueryInterface(riid, out);
}

ULONG STDMETHODCALLTYPE Device::AddRef() {
    __atomic_add_fetch(&refs, 1, __ATOMIC_SEQ_CST);
    return real->AddRef();
}

ULONG STDMETHODCALLTYPE Device::Release() {
    IDirect3DDevice9 *d = real;
    if (__atomic_sub_fetch(&refs, 1, __ATOMIC_SEQ_CST) == 0) {
        save_current();
        g_device = nullptr;
        delete this;
    }
    return d->Release();
}

HRESULT STDMETHODCALLTYPE Device::Reset(D3DPRESENT_PARAMETERS *pp) {
    HRESULT hr = real->Reset(pp);
    resync(real);
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::Present(const RECT *src_rect, const RECT *dst_rect, HWND window,
                                          const RGNDATA *dirty) {
    if (pthread_equal(pthread_self(), g_main_thread)) {
        main_thread_work();
    }
    calllog::present();
    return real->Present(src_rect, dst_rect, window, dirty);
}

HRESULT STDMETHODCALLTYPE Device::BeginScene() {
    BH_CL("BeginScene");
    HRESULT hr = real->BeginScene();
    if (SUCCEEDED(hr)) {
        g_in_scene = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::EndScene() {
    BH_CL("EndScene");
    HRESULT hr = real->EndScene();
    g_in_scene = false;
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetRenderTarget(DWORD index, IDirect3DSurface9 *surface) {
    if (calllog::out != nullptr) {
        char b[96];
        BH_CL("SetRenderTarget %lu %s", (unsigned long)index, calllog::surf(surface, b, sizeof(b)));
    }
    HRESULT hr = real->SetRenderTarget(index, surface);
    if (SUCCEEDED(hr) && index < 4 && !g_in_sb_record) {
        D3DSURFACE_DESC desc;
        uint32_t format = 0, ms = 0;
        if (surface != nullptr && SUCCEEDED(surface->GetDesc(&desc))) {
            format = desc.Format, ms = desc.MultiSampleType;
        }
        g_state.rt[index] = format;
        if (index == 0) {
            g_state.rt_ms = ms;
        }
        g_changed = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetDepthStencilSurface(IDirect3DSurface9 *surface) {
    if (calllog::out != nullptr) {
        char b[96];
        BH_CL("SetDepthStencilSurface %s", calllog::surf(surface, b, sizeof(b)));
    }
    HRESULT hr = real->SetDepthStencilSurface(surface);
    if (SUCCEEDED(hr) && !g_in_sb_record) {
        D3DSURFACE_DESC desc;
        g_state.ds = surface != nullptr && SUCCEEDED(surface->GetDesc(&desc)) ? desc.Format : 0;
        g_changed = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetRenderState(D3DRENDERSTATETYPE state, DWORD value) {
    BH_CL("SetRenderState %u %lx", (unsigned)state, (unsigned long)value);
    if (state < 256 && !g_in_sb_record && g_state.rs[state] != value) {
        g_state.rs[state] = value;
        g_changed = true;
    }
    return real->SetRenderState(state, value);
}

/* A state block the game (or D3DX) made: applying it changes the device's state behind the proxy's back. */
class StateBlock final : public IDirect3DStateBlock9 {
public:
    StateBlock(IDirect3DStateBlock9 *sb, IDirect3DDevice9 *device) : real(sb), device(device) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **out) override {
        if (out != nullptr && (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DStateBlock9))) {
            AddRef();
            *out = this;
            return S_OK;
        }
        return real->QueryInterface(riid, out);
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        __atomic_add_fetch(&refs, 1, __ATOMIC_SEQ_CST);
        return real->AddRef();
    }
    ULONG STDMETHODCALLTYPE Release() override {
        IDirect3DStateBlock9 *sb = real;
        if (__atomic_sub_fetch(&refs, 1, __ATOMIC_SEQ_CST) == 0) {
            delete this;
        }
        return sb->Release();
    }
    HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9 **out) override {
        if (out == nullptr) {
            return D3DERR_INVALIDCALL;
        }
        device->AddRef();
        *out = device;
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE Capture() override { return real->Capture(); }
    HRESULT STDMETHODCALLTYPE Apply() override {
        BH_CL("StateBlock::Apply");
        HRESULT hr = real->Apply();
        g_resync = true;
        return hr;
    }

private:
    IDirect3DStateBlock9 *real;
    IDirect3DDevice9 *device;
    ULONG refs = 1;
};

HRESULT STDMETHODCALLTYPE Device::CreateStateBlock(D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9 **out) {
    HRESULT hr = real->CreateStateBlock(type, out);
    if (SUCCEEDED(hr) && out != nullptr && *out != nullptr) {
        *out = new StateBlock(*out, this);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::BeginStateBlock() {
    HRESULT hr = real->BeginStateBlock();
    if (SUCCEEDED(hr)) {
        g_in_sb_record = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::EndStateBlock(IDirect3DStateBlock9 **out) {
    HRESULT hr = real->EndStateBlock(out);
    g_in_sb_record = false;
    if (SUCCEEDED(hr) && out != nullptr && *out != nullptr) {
        *out = new StateBlock(*out, this);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetTexture(DWORD stage, IDirect3DBaseTexture9 *texture) {
    if (calllog::out != nullptr) {
        char b[96];
        BH_CL("SetTexture %lu %s", (unsigned long)stage, calllog::tex(texture, b, sizeof(b)));
    }
    int i = sampler_index(stage);
    if (i >= 0 && !g_in_sb_record) {
        g_state.tex[i] = texture;
        g_state.info_stale[i] = true;
        g_changed = true;
    }
    return real->SetTexture(stage, texture);
}

HRESULT STDMETHODCALLTYPE Device::SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) {
    BH_CL("SetTextureStageState %lu %u %lx", (unsigned long)stage, (unsigned)type, (unsigned long)value);
    if (stage < (DWORD)kStages && type < 33 && !g_in_sb_record && g_state.tss[stage][type] != value) {
        g_state.tss[stage][type] = value;
        g_changed = true;
    }
    return real->SetTextureStageState(stage, type, value);
}

HRESULT STDMETHODCALLTYPE Device::SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) {
    BH_CL("SetSamplerState %lu %u %lx", (unsigned long)sampler, (unsigned)type, (unsigned long)value);
    int i = sampler_index(sampler);
    if (i >= 0 && type < 14 && !g_in_sb_record && g_state.ss[i][type] != value) {
        g_state.ss[i][type] = value;
        g_changed = true;
    }
    return real->SetSamplerState(sampler, type, value);
}

HRESULT STDMETHODCALLTYPE Device::DrawPrimitive(D3DPRIMITIVETYPE type, UINT start, UINT count) {
    record_draw(type, 0);
    calllog::draw(real, "DrawPrimitive", type, (INT)start, 0, count * 3, 0, count);
    return real->DrawPrimitive(type, start, count);
}

HRESULT STDMETHODCALLTYPE Device::DrawIndexedPrimitive(D3DPRIMITIVETYPE type, INT base, UINT min, UINT vertices,
                                                       UINT start, UINT count) {
    record_draw(type, 0);
    calllog::draw(real, "DrawIndexedPrimitive", type, base, min, vertices, start, count);
    return real->DrawIndexedPrimitive(type, base, min, vertices, start, count);
}

HRESULT STDMETHODCALLTYPE Device::DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT count, const void *data, UINT stride) {
    record_draw(type, stride);
    calllog::draw_up("DrawPrimitiveUP", type, count, 0, nullptr, D3DFMT_UNKNOWN, data, stride);
    return real->DrawPrimitiveUP(type, count, data, stride);
}

HRESULT STDMETHODCALLTYPE Device::DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE type, UINT min, UINT vertices, UINT count,
                                                         const void *indices, D3DFORMAT format, const void *data,
                                                         UINT stride) {
    record_draw(type, stride);
    calllog::draw_up("DrawIndexedPrimitiveUP", type, count, vertices, indices, format, data, stride);
    return real->DrawIndexedPrimitiveUP(type, min, vertices, count, indices, format, data, stride);
}

HRESULT STDMETHODCALLTYPE Device::CreateVertexDeclaration(const D3DVERTEXELEMENT9 *elements,
                                                          IDirect3DVertexDeclaration9 **out) {
    HRESULT hr = real->CreateVertexDeclaration(elements, out);
    if (SUCCEEDED(hr) && out != nullptr && *out != nullptr) {
        Words w = decl_words(elements);
        std::lock_guard<std::mutex> lock(g_mutex);
        g_decls[*out] = std::move(w);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetVertexDeclaration(IDirect3DVertexDeclaration9 *decl) {
    if (calllog::out != nullptr) {
        D3DVERTEXELEMENT9 e[65];
        UINT n = 0;
        if (decl != nullptr && SUCCEEDED(decl->GetDeclaration(nullptr, &n)) && n <= 65 &&
            SUCCEEDED(decl->GetDeclaration(e, &n))) {
            calllog::decl(e);
        } else {
            BH_CL("SetVertexDeclaration null");
        }
    }
    HRESULT hr = real->SetVertexDeclaration(decl);
    if (SUCCEEDED(hr) && !g_in_sb_record) {
        bool found = false;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            auto it = g_decls.find(decl);
            if (it != g_decls.end()) {
                g_state.decl = it->second;
                found = true;
            }
        }
        if (!found) {
            g_state.decl = decl_words(decl);
        }
        g_changed = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetFVF(DWORD fvf) {
    BH_CL("SetFVF %lx", (unsigned long)fvf);
    HRESULT hr = real->SetFVF(fvf);
    if (SUCCEEDED(hr) && !g_in_sb_record) {
        bool found = false;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            auto it = g_fvf_decls.find(fvf);
            if (it != g_fvf_decls.end()) {
                g_state.decl = it->second;
                found = true;
            }
        }
        if (!found) {
            IDirect3DVertexDeclaration9 *decl = nullptr;
            real->GetVertexDeclaration(&decl);
            g_state.decl = decl_words(decl);
            if (decl != nullptr) {
                decl->Release();
            }
            std::lock_guard<std::mutex> lock(g_mutex);
            g_fvf_decls[fvf] = g_state.decl;
        }
        g_changed = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::CreateVertexShader(const DWORD *code, IDirect3DVertexShader9 **out) {
    HRESULT hr = real->CreateVertexShader(code, out);
    if (SUCCEEDED(hr) && out != nullptr) {
        note_shader(*out);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetVertexShader(IDirect3DVertexShader9 *shader) {
    BH_CL("SetVertexShader %016llx", (unsigned long long)shader_info(shader).hash);
    HRESULT hr = real->SetVertexShader(shader);
    if (SUCCEEDED(hr) && !g_in_sb_record) {
        g_state.vs = shader_info(shader);
        g_changed = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetVertexShaderConstantB(UINT start, const BOOL *data, UINT count) {
    for (UINT i = 0; calllog::out != nullptr && data != nullptr && i < count; i++) {
        BH_CL("VSB b%u %d", start + i, (int)data[i]);
    }
    HRESULT hr = real->SetVertexShaderConstantB(start, data, count);
    if (SUCCEEDED(hr) && data != nullptr && !g_in_sb_record) {
        for (UINT i = 0; i < count && start + i < 16; i++) {
            uint32_t bit = 1u << (start + i);
            g_state.vsb = data[i] ? g_state.vsb | bit : g_state.vsb & ~bit;
        }
        g_changed = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetStreamSource(UINT stream, IDirect3DVertexBuffer9 *vb, UINT offset, UINT stride) {
    if (calllog::out != nullptr) {
        D3DVERTEXBUFFER_DESC d;
        if (vb == nullptr || FAILED(vb->GetDesc(&d))) {
            BH_CL("SetStreamSource %u null off=%u stride=%u", stream, offset, stride);
        } else {
            BH_CL("SetStreamSource %u vb(size=%u use=%lx fvf=%lx pool=%u) off=%u stride=%u", stream, d.Size,
                  (unsigned long)d.Usage, (unsigned long)d.FVF, (unsigned)d.Pool, offset, stride);
        }
    }
    if (stream < 16 && !g_in_sb_record && g_state.stride[stream] != stride) {
        g_state.stride[stream] = stride;
        g_changed = true;
    }
    return real->SetStreamSource(stream, vb, offset, stride);
}

HRESULT STDMETHODCALLTYPE Device::SetStreamSourceFreq(UINT stream, UINT divider) {
    BH_CL("SetStreamSourceFreq %u %u", stream, divider);
    if (stream < 16 && !g_in_sb_record && g_state.freq[stream] != divider) {
        g_state.freq[stream] = divider;
        g_changed = true;
    }
    return real->SetStreamSourceFreq(stream, divider);
}

HRESULT STDMETHODCALLTYPE Device::CreatePixelShader(const DWORD *code, IDirect3DPixelShader9 **out) {
    HRESULT hr = real->CreatePixelShader(code, out);
    if (SUCCEEDED(hr) && out != nullptr) {
        note_shader(*out);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetPixelShader(IDirect3DPixelShader9 *shader) {
    BH_CL("SetPixelShader %016llx", (unsigned long long)shader_info(shader).hash);
    HRESULT hr = real->SetPixelShader(shader);
    if (SUCCEEDED(hr) && !g_in_sb_record) {
        g_state.ps = shader_info(shader);
        g_changed = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::SetPixelShaderConstantB(UINT start, const BOOL *data, UINT count) {
    for (UINT i = 0; calllog::out != nullptr && data != nullptr && i < count; i++) {
        BH_CL("PSB b%u %d", start + i, (int)data[i]);
    }
    HRESULT hr = real->SetPixelShaderConstantB(start, data, count);
    if (SUCCEEDED(hr) && data != nullptr && !g_in_sb_record) {
        for (UINT i = 0; i < count && start + i < 16; i++) {
            uint32_t bit = 1u << (start + i);
            g_state.psb = data[i] ? g_state.psb | bit : g_state.psb & ~bit;
        }
        g_changed = true;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Device::StretchRect(IDirect3DSurface9 *src, const RECT *src_rect, IDirect3DSurface9 *dst,
                                              const RECT *dst_rect, D3DTEXTUREFILTERTYPE filter) {
    if (calllog::out != nullptr) {
        char a[96], b[96];
        BH_CL("StretchRect %s -> %s filter=%u", calllog::surf(src, a, sizeof(a)), calllog::surf(dst, b, sizeof(b)),
              (unsigned)filter);
    }
    D3DSURFACE_DESC sd, dd;
    if (src != nullptr && dst != nullptr && SUCCEEDED(src->GetDesc(&sd)) && SUCCEEDED(dst->GetDesc(&dd))) {
        LONG sw = src_rect ? src_rect->right - src_rect->left : (LONG)sd.Width;
        LONG sh = src_rect ? src_rect->bottom - src_rect->top : (LONG)sd.Height;
        LONG dw = dst_rect ? dst_rect->right - dst_rect->left : (LONG)dd.Width;
        LONG dh = dst_rect ? dst_rect->bottom - dst_rect->top : (LONG)dd.Height;
        DWORD kinds = D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL;
        Words w = {KIND_BLIT, (uint32_t)sd.Format, (uint32_t)dd.Format, (uint32_t)filter,
                   (sw != dw || sh != dh) ? 1u : 0u, (uint32_t)sd.MultiSampleType, (uint32_t)dd.MultiSampleType,
                   sd.Usage & kinds, dd.Usage & kinds};
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_current != nullptr) {
            add_key(w);
        }
    }
    return real->StretchRect(src, src_rect, dst, dst_rect, filter);
}

} // namespace bhprecomp

using namespace bhprecomp;

extern "C" void *bh_precomp_wrap_device(void *device) {
    const char *v = getenv("BH_SHADER_PRECOMPILE");
    if (device == nullptr || (v != nullptr && strcmp(v, "0") == 0)) {
        if (device != nullptr) {
            bh_port_log("shader precompile: off (BH_SHADER_PRECOMPILE=0)");
        }
        return device;
    }
    if (g_device != nullptr) {
        return device; /* one device at a time */
    }
    static bool once;
    if (!once) {
        once = true;
        atexit(at_exit);
    }
    g_enabled = true;
    g_debug = getenv("BH_SHADER_PRECOMPILE_DEBUG") != nullptr && strcmp(getenv("BH_SHADER_PRECOMPILE_DEBUG"), "0") != 0;
    g_main_thread = pthread_self();
    g_device = new Device(static_cast<IDirect3DDevice9 *>(device));
    calllog::init();
    resync(g_device->real);
    return static_cast<IDirect3DDevice9 *>(g_device);
}

extern "C" void *bh_precomp_real_device(void *device) {
    if (g_device != nullptr && device == static_cast<IDirect3DDevice9 *>(g_device)) {
        return g_device->real;
    }
    return device;
}

extern "C" void bh_precomp_level_loaded(const char *level) {
    std::string name = level != nullptr ? level : "";
    std::string previous;

    if (!g_enabled || g_device == nullptr || name.empty()) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        previous = g_current_name;
        g_current = nullptr; /* no recording while the job runs: its draws are the loading screen's */
        g_current_name.clear();
    }
    if (!previous.empty()) {
        save_level(previous);
    }
    if (pthread_equal(pthread_self(), g_main_thread)) {
        Precompiler p(name);
        while (!p.step(1e9)) {
        }
    } else {
        std::unique_lock<std::mutex> lock(g_job_mutex);
        g_job_level = name;
        g_job_state = JOB_PENDING;
        /* The main thread takes it at its next Present; give up if it doesn't start within 60 s. */
        if (!g_job_cv.wait_for(lock, std::chrono::seconds(60), [] { return g_job_state.load() != JOB_PENDING; })) {
            g_job_state = JOB_NONE;
            bh_port_log("shader precompile: %s: the main thread didn't take the job in 60 s: none", name.c_str());
        } else {
            g_job_cv.wait(lock, [] { return g_job_state.load() == JOB_DONE; });
            g_job_state = JOB_NONE;
        }
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    g_levels[name];
    g_current = &g_levels[name];
    g_current_name = name;
    g_changed = true;
    g_last_hash = 0;
    g_last_save = now_ms();
}
