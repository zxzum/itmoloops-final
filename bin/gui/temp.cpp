#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <SDL.h>

#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include "tinyfiledialogs.h"

#include "dsl/parser.h"
#include "itmoloops.h"

namespace {

struct UiStatus {
    enum Kind { kIdle = 0, kOk = 1, kBad = 2, kBusy = 3 } kind = kIdle;
    std::string text = "Ready";
};

struct AppState {
    std::string score_path;
    std::string samples_dir;

    std::string out_dir = ".";
    std::string out_name = "output.wav";

    std::string last_out_path;

    std::string score_text;
    std::vector<char> score_buf;
    bool dirty = false;

    ScoreData score;
    bool has_score = false;

    UiStatus status;
    std::vector<std::string> log;
    bool rendering = false;

    int active_tab = 0;
    char selected_pattern[64] = "main";
};

std::string NowTime() {
    using namespace std::chrono;
    const auto t = system_clock::to_time_t(system_clock::now());
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    return std::string(buf);
}

void PushLog(AppState& s, const std::string& line) {
    s.log.push_back("[" + NowTime() + "] " + line);
    if (s.log.size() > 400) s.log.erase(s.log.begin(), s.log.begin() + 100);
}

bool ReadTextFile(const std::string& path, std::string* out) {
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    *out = ss.str();
    return true;
}

bool WriteTextFile(const std::string& path, const std::string& text) {
    std::ofstream f(path);
    if (!f) return false;
    f << text;
    return true;
}

std::string NormalizeSlashes(std::string p) {
    for (char& c : p) if (c == '\\') c = '/';
    return p;
}

std::string DirName(std::string p) {
    p = NormalizeSlashes(p);
    const std::size_t pos = p.find_last_of('/');
    if (pos == std::string::npos) return ".";
    if (pos == 0) return "/";
    return p.substr(0, pos);
}

std::string JoinPath(std::string a, std::string b) {
    a = NormalizeSlashes(a);
    b = NormalizeSlashes(b);
    if (a.empty()) return b;
    if (!a.empty() && a.back() == '/') return a + b;
    return a + "/" + b;
}

void ApplyTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    // st.WindowRounding = 10.0f;
    // st.FrameRounding = 8.0f;
    // st.PopupRounding = 8.0f;
    // st.ScrollbarRounding = 8.0f;
    // st.GrabRounding = 8.0f;
    // st.TabRounding = 8.0f;
    st.WindowPadding = ImVec2(14, 12);
    st.FramePadding = ImVec2(10, 8);
    st.ItemSpacing = ImVec2(10, 10);
}

void SetStatus(AppState& s, UiStatus::Kind k, std::string t) {
    s.status.kind = k;
    s.status.text = std::move(t);
}

void OpenExternal(const std::string& path) {
    const std::string p = path;
#ifdef _WIN32
    std::string cmd = "start \"\" \"" + p + "\"";
#elif __APPLE__
    std::string cmd = "open \"" + p + "\"";
#else
    std::string cmd = "xdg-open \"" + p + "\"";
#endif
    std::system(cmd.c_str());
}

void EnsureEditorBuffer(AppState& s) {
    if (s.score_buf.empty()) s.score_buf.assign(16, '\0');
    const std::size_t need = s.score_text.size() + 4096;
    if (s.score_buf.size() < need) s.score_buf.resize(need, '\0');
    std::snprintf(s.score_buf.data(), s.score_buf.size(), "%s", s.score_text.c_str());
}

void SyncEditorBufferToText(AppState& s) {
    s.score_text = std::string(s.score_buf.data());
}

static int InputTextCallback_Resize(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* str = static_cast<std::string*>(data->UserData);
        str->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = str->data();
    }
    return 0;
}

static bool InputTextString(const char* label, std::string* str, ImGuiInputTextFlags flags = 0) {
    flags |= ImGuiInputTextFlags_CallbackResize;
    if (str->capacity() < str->size() + 1) str->reserve(str->size() + 64);
    return ImGui::InputText(label, str->data(), str->capacity() + 1, flags, InputTextCallback_Resize, str);
}

void LoadScore(AppState& s) {
    if (s.score_path.empty()) return;

    std::string text;
    if (!ReadTextFile(s.score_path, &text)) {
        s.has_score = false;
        s.score_text.clear();
        SetStatus(s, UiStatus::kBad, "Failed to read score file");
        PushLog(s, "ERROR: cant read score: " + s.score_path);
        return;
    }

    s.score_text = text;
    s.dirty = false;
    EnsureEditorBuffer(s);

    ScoreData parsed;
    if (!dsl::ParseScore(s.score_path, &parsed)) {
        s.has_score = false;
        SetStatus(s, UiStatus::kBad, "Parse error (see log)");
        PushLog(s, "ERROR: parse failed: " + s.score_path);
        return;
    }

    s.score = std::move(parsed);
    s.has_score = true;
    SetStatus(s, UiStatus::kOk, "Loaded & parsed");
    PushLog(s, "Loaded: " + s.score_path);
}

void ParseEditorText(AppState& s) {
    if (s.out_dir.empty()) return;
    const std::string tmp = JoinPath(s.out_dir, ".itmoloops_gui_tmp_score.txt");

    SyncEditorBufferToText(s);
    if (!WriteTextFile(tmp, s.score_text)) {
        SetStatus(s, UiStatus::kBad, "Failed to write temp score for parse");
        PushLog(s, "ERROR: cant write temp score: " + tmp);
        s.has_score = false;
        return;
    }

    ScoreData parsed;
    if (!dsl::ParseScore(tmp, &parsed)) {
        s.has_score = false;
        SetStatus(s, UiStatus::kBad, "Parse error (unsaved text)");
        PushLog(s, "ERROR: parse failed for editor text");
        return;
    }

    s.score = std::move(parsed);
    s.has_score = true;
    SetStatus(s, UiStatus::kOk, "Parsed editor text (not saved)");
    PushLog(s, "Parsed editor text");
}

void SaveScore(AppState& s) {
    if (s.score_path.empty()) return;

    SyncEditorBufferToText(s);

    if (!WriteTextFile(s.score_path, s.score_text)) {
        SetStatus(s, UiStatus::kBad, "Save failed");
        PushLog(s, "ERROR: save failed: " + s.score_path);
        return;
    }

    s.dirty = false;
    PushLog(s, "Saved: " + s.score_path);

    ScoreData parsed;
    if (!dsl::ParseScore(s.score_path, &parsed)) {
        s.has_score = false;
        SetStatus(s, UiStatus::kBad, "Saved, but parse failed");
        PushLog(s, "ERROR: parse failed after save");
        return;
    }

    s.score = std::move(parsed);
    s.has_score = true;
    SetStatus(s, UiStatus::kOk, "Saved & parsed");
}

bool CanRender(const AppState& s) {
    if (s.rendering) return false;
    if (s.score_path.empty()) return false;
    if (s.out_dir.empty() || s.out_name.empty()) return false;
    if (s.dirty) return false;
    return true;
}

void Render(AppState& s) {
    if (!CanRender(s)) return;

    s.rendering = true;
    SetStatus(s, UiStatus::kBusy, "Rendering…");

    std::string out_path = JoinPath(s.out_dir, s.out_name);
    PushLog(s, "Render -> " + out_path);

    itmoloops::RenderConfig cfg;
    cfg.samples_dir = s.samples_dir;

    const int code = itmoloops::RenderToFile(s.score_path, out_path, cfg);
    if (code == 0) {
        s.last_out_path = out_path;
        SetStatus(s, UiStatus::kOk, "Render complete");
        PushLog(s, "OK: render complete");
    } else {
        SetStatus(s, UiStatus::kBad, "Render failed (see console/log)");
        PushLog(s, "ERROR: itmoloops exit code " + std::to_string(code));
    }

    s.rendering = false;
}

void UiHeader(AppState& s) {
    ImGui::TextUnformatted("ITMO Loops");
    ImGui::SameLine();

    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 240);

    ImVec4 col = ImVec4(0.75f, 0.75f, 0.75f, 1.0f);
    if (s.status.kind == UiStatus::kOk) col = ImVec4(0.35f, 0.85f, 0.45f, 1.0f);
    if (s.status.kind == UiStatus::kBad) col = ImVec4(0.95f, 0.35f, 0.35f, 1.0f);
    if (s.status.kind == UiStatus::kBusy) col = ImVec4(0.95f, 0.75f, 0.25f, 1.0f);

    ImGui::TextColored(col, "%s", s.status.text.c_str());
    ImGui::Separator();
}

void UiPickers(AppState& s) {
    ImGui::TextUnformatted("Inputs");
    ImGui::Separator();

    ImGui::TextUnformatted("Score file");
    ImGui::SetNextItemWidth(-110);
    InputTextString("##score_path", &s.score_path);
    ImGui::SameLine();
    if (ImGui::Button("Browse##score", ImVec2(90, 0))) {
        const char* patterns[] = {"*.txt", "*.itmo"};
        const char* r = tinyfd_openFileDialog("Open score", s.score_path.c_str(), 2, patterns, "Score files", 0);
        if (r) s.score_path = r;
    }

    if (ImGui::Button("Load", ImVec2(-1, 0))) LoadScore(s);

    ImGui::Spacing();

    ImGui::TextUnformatted("Samples directory (optional)");
    ImGui::SetNextItemWidth(-110);
    InputTextString("##samples_dir", &s.samples_dir);
    ImGui::SameLine();
    if (ImGui::Button("Browse##samples", ImVec2(90, 0))) {
        const char* r = tinyfd_selectFolderDialog("Select samples directory", s.samples_dir.empty() ? nullptr : s.samples_dir.c_str());
        if (r) s.samples_dir = r;
    }

    ImGui::Spacing();
    ImGui::TextUnformatted("Output");
    ImGui::Separator();

    ImGui::TextUnformatted("Output directory");
    ImGui::SetNextItemWidth(-110);
    InputTextString("##out_dir", &s.out_dir);
    ImGui::SameLine();
    if (ImGui::Button("Browse##outdir", ImVec2(90, 0))) {
        const char* r = tinyfd_selectFolderDialog("Select output directory", s.out_dir.empty() ? nullptr : s.out_dir.c_str());
        if (r) s.out_dir = r;
    }

    ImGui::TextUnformatted("Output file name");
    ImGui::SetNextItemWidth(-1);

    ImGui::Spacing();
    ImGui::TextUnformatted("Render");
    ImGui::Separator();
    InputTextString("##out_name", &s.out_name);

    const bool can = CanRender(s);
    if (!can) ImGui::BeginDisabled();
    if (ImGui::Button(s.rendering ? "Rendering…" : "Render WAV", ImVec2(-1, 40))) Render(s);
    if (!can) ImGui::EndDisabled();

    if (s.dirty) {
        ImGui::Spacing();
        ImGui::TextDisabled("Editor has unsaved changes. Save to render.");
    }

    if (!s.last_out_path.empty()) {
        ImGui::Spacing();
        if (ImGui::Button("Open output file", ImVec2(-1, 0))) OpenExternal(s.last_out_path);
        if (ImGui::Button("Open output folder", ImVec2(-1, 0))) OpenExternal(DirName(s.last_out_path));
    }
}

void UiEditor(AppState& s) {
    if (s.score_path.empty()) {
        ImGui::TextUnformatted("Pick a score file to start.");
        return;
    }

    if (s.score_buf.empty()) EnsureEditorBuffer(s);

    ImGui::TextUnformatted("Editor");
    ImGui::SameLine();
    if (s.dirty) ImGui::TextColored(ImVec4(0.95f, 0.75f, 0.25f, 1.0f), "* modified");

    if (ImGui::Button("Save", ImVec2(120, 0))) SaveScore(s);
    ImGui::SameLine();
    if (ImGui::Button("Re-parse", ImVec2(120, 0))) ParseEditorText(s);
    ImGui::SameLine();
    if (ImGui::Button("Reload file", ImVec2(120, 0))) LoadScore(s);

    ImGui::Spacing();

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    if (ImGui::InputTextMultiline("##score_editor", s.score_buf.data(), s.score_buf.size(), avail, ImGuiInputTextFlags_AllowTabInput)) {
        s.dirty = true;
    }
}

void UiInstruments(AppState& s) {
    if (!s.has_score) {
        ImGui::TextUnformatted("No parsed score.");
        return;
    }

    if (ImGui::BeginTable("inst_table", 4,
                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                          ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY,
                          ImVec2(0, 0))) {
        ImGui::TableSetupColumn("Name");
        ImGui::TableSetupColumn("Type");
        ImGui::TableSetupColumn("Params");
        ImGui::TableSetupColumn("Effects");
        ImGui::TableHeadersRow();

        for (const auto& kv : s.score.instruments) {
            const InstrumentCfg& inst = kv.second;

            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(inst.name.c_str());

            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(inst.type.c_str());

            ImGui::TableSetColumnIndex(2);
            {
                std::ostringstream p;
                if (inst.type == "sampler") {
                    p << "sample=" << inst.sample << " root=" << inst.root_note;
                    if (inst.loop_a >= 0 && inst.loop_b > inst.loop_a) p << " loop=" << inst.loop_a << "," << inst.loop_b;
                } else if (inst.type == "square") {
                    p << "duty=" << inst.duty;
                }
                p << " atk=" << inst.attack << " rel=" << inst.release;
                ImGui::TextWrapped("%s", p.str().c_str());
            }

            ImGui::TableSetColumnIndex(3);
            if (inst.effects.empty()) {
                ImGui::TextDisabled("-");
            } else {
                for (const auto& fx : inst.effects) {
                    ImGui::Text("%s (a=%.3f b=%.3f)", fx.type.c_str(), fx.a, fx.b);
                }
            }
        }

        ImGui::EndTable();
    }
}

void UiPatterns(AppState& s) {
    if (!s.has_score) {
        ImGui::TextUnformatted("No parsed score.");
        return;
    }

    if (ImGui::BeginTable("pat_table", 3,
                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                          ImGuiTableFlags_Resizable,
                          ImVec2(0, 220))) {
        ImGui::TableSetupColumn("Name");
        ImGui::TableSetupColumn("Resolution");
        ImGui::TableSetupColumn("Events");
        ImGui::TableHeadersRow();

        for (const auto& kv : s.score.patterns) {
            const Pattern& p = kv.second;
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(p.name.c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%d", p.res);
            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%d", static_cast<int>(p.acts.size()));
        }

        ImGui::EndTable();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextUnformatted("Details");
    ImGui::SameLine();
    ImGui::TextDisabled("pattern name:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(240);
    ImGui::InputText("##selected_pattern", s.selected_pattern, sizeof(s.selected_pattern));

    auto it = s.score.patterns.find(s.selected_pattern);
    if (it == s.score.patterns.end()) {
        ImGui::Spacing();
        ImGui::TextDisabled("Pattern not found.");
        return;
    }

    const Pattern& p = it->second;
    ImGui::Text("resolution=%d  events=%d", p.res, static_cast<int>(p.acts.size()));

    ImGui::BeginChild("pat_events", ImVec2(0, 0), true);
    int shown = 0;
    for (const PatternAction& a : p.acts) {
        if (shown++ > 250) { ImGui::TextUnformatted("..."); break; }
        if (a.is_call) {
            ImGui::Text("call  t=%.3f  @%s", a.note.start_sec, a.call.c_str());
        } else {
            ImGui::Text("note  t=%.3f  %s %s dur=%.3f vel=%d",
                        a.note.start_sec, a.note.inst.c_str(), a.note.pitch.c_str(),
                        a.note.dur_sec, a.note.vel);
        }
    }
    ImGui::EndChild();
}

void UiSummary(AppState& s) {
    if (!s.has_score) {
        ImGui::TextUnformatted("No parsed score.");
        return;
    }

    std::ostringstream out;
    out << "bpm: " << s.score.bpm << "\n";
    out << "instruments: " << s.score.instruments.size() << "\n";
    out << "patterns: " << s.score.patterns.size() << "\n";
    out << "has main: " << (s.score.patterns.count("main") ? "yes" : "no") << "\n";

    if (s.score.patterns.count("main")) {
        const double len = dsl::ComputePatternLen("main", &s.score.patterns);
        out << "main length: " << len << " sec\n";
    }

    ImGui::TextUnformatted(out.str().c_str());
}

void UiLog(AppState& s) {
    if (ImGui::Button("Clear", ImVec2(100, 0))) s.log.clear();
    ImGui::SameLine();
    ImGui::TextDisabled("%zu lines", s.log.size());

    ImGui::Spacing();
    ImGui::BeginChild("log_view", ImVec2(0, 0), true);
    for (const auto& line : s.log) ImGui::TextUnformatted(line.c_str());
    ImGui::EndChild();
}

void UiTabs(AppState& s) {
    const char* tabs[] = {"Editor", "Instruments", "Patterns", "Summary", "Log"};

    for (int i = 0; i < 5; ++i) {
        if (i) ImGui::SameLine();
        const bool selected = (s.active_tab == i);
        if (selected) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.45f, 0.85f, 1.0f));
        if (ImGui::Button(tabs[i], ImVec2(120, 0))) s.active_tab = i;
        if (selected) ImGui::PopStyleColor();
    }

    ImGui::Separator();
    ImGui::Spacing();

    if (s.active_tab == 0) UiEditor(s);
    if (s.active_tab == 1) UiInstruments(s);
    if (s.active_tab == 2) UiPatterns(s);
    if (s.active_tab == 3) UiSummary(s);
    if (s.active_tab == 4) UiLog(s);
}

void UiRoot(AppState& s) {
    ImGuiViewport* vp = ImGui::GetMainViewport();

    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);

    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoSavedSettings;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12, 12));

    ImGui::Begin("Root", nullptr, flags);

    UiHeader(s);

    const float left_w = 360.0f;
    ImGui::BeginChild("sidebar", ImVec2(left_w, 0), true);
    UiPickers(s);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("main_area", ImVec2(0, 0), false);
    UiTabs(s);
    ImGui::EndChild();

    ImGui::End();

    ImGui::PopStyleVar(3);
}

void SetupImGuiHiDPI(SDL_Window* window, SDL_Renderer* renderer) {
    ImGuiIO& io = ImGui::GetIO();

    int win_w = 0, win_h = 0;
    int out_w = 0, out_h = 0;
    SDL_GetWindowSize(window, &win_w, &win_h);
    SDL_GetRendererOutputSize(renderer, &out_w, &out_h);

    float dpi_scale = 1.0f;
    if (win_w > 0 && out_w > 0) dpi_scale = (float)out_w / (float)win_w;

    SDL_RenderSetScale(renderer, dpi_scale, dpi_scale);

    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

    io.Fonts->Clear();
    ImFontConfig cfg;
    cfg.SizePixels = 10.0f * dpi_scale;
    io.Fonts->AddFontDefault(&cfg);
    io.Fonts->Build();

    ImGui::StyleColorsDark();
    ApplyTheme();
}


}  // namespace

int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) return 1;

    SDL_Window* window = SDL_CreateWindow(
        "ITMO Loops GUI",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1120, 720,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!window) return 1;

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    if (!renderer) return 1;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);

    SetupImGuiHiDPI(window, renderer);

    AppState state;

    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL2_ProcessEvent(&e);
            if (e.type == SDL_QUIT) running = false;
            if (e.type == SDL_WINDOWEVENT &&
                e.window.event == SDL_WINDOWEVENT_CLOSE &&
                e.window.windowID == SDL_GetWindowID(window)) {
                running = false;
            }
        }

        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        UiRoot(state);

        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 18, 18, 22, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }

    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
