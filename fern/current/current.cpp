// current.cpp: how the current spreads through the copper of a real circuit board, for any setting of its loads.
//
//   current numbers  <gerber folder>              the checks of the solver, and the results
//   current settings <gerber folder>              a few settings solved directly, as JSON: what the page's sums are tested against
//   current pack     <gerber folder> <out folder> writes flow.bin (the fields and the drawing) and, for the fan controller, facts.json
//
// It knows our boards by the names of their files: the 24 V fan controller, the CO2 light and Fern, the plant monitor.
// Section 3 has a function for each.
//
// 1  read the factory files (Gerber copper with net and pad names, silkscreen, outline, drill)
// 2  lay each net on a grid of 0.05 or 0.1 mm, its layers joined by plated holes and soldered legs
// 3  solve div(sigma t grad V) = 0 per net: conjugate gradients with a multigrid preconditioner
// 4  once for every pin that carries current: 1 A in there, 1 A out at the net's reference pin
// 5  copper is linear, so any setting of the loads is a weighted sum of those solutions
//
// Plain C++20, no libraries. Units: mm, A, V, S unless a name says otherwise.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using std::string;
using std::vector;

// ------------------------------------------------------------------------------------------------
// Small tools

constexpr int kThreads = 4;
constexpr double kPi = 3.14159265358979323846;

struct Vec { double x = 0, y = 0; };
static Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }
static double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
static double length(Vec a) { return std::sqrt(dot(a, a)); }
static double now() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// Four threads that stay alive; work is cut into fixed pieces, so results never depend on timing.
class Pool {
    vector<std::thread> threads;
    std::mutex m;
    std::condition_variable start, done;
    const std::function<void(int)>* job = nullptr;
    int round = 0, busy = 0;
    bool quit = false;

public:
    Pool() {
        for (int k = 1; k < kThreads; k++)
            threads.emplace_back([this, k] {
                int seen = 0;
                for (;;) {
                    const std::function<void(int)>* f;
                    {
                        std::unique_lock<std::mutex> lock(m);
                        start.wait(lock, [&] { return quit || round != seen; });
                        if (quit) return;
                        seen = round;
                        f = job;
                    }
                    (*f)(k);
                    std::lock_guard<std::mutex> lock(m);
                    if (--busy == 0) done.notify_one();
                }
            });
    }
    ~Pool() {
        { std::lock_guard<std::mutex> lock(m); quit = true; }
        start.notify_all();
        for (auto& t : threads) t.join();
    }
    void each(const std::function<void(int)>& f) {
        { std::lock_guard<std::mutex> lock(m); job = &f; busy = kThreads - 1; round++; }
        start.notify_all();
        f(0);
        std::unique_lock<std::mutex> lock(m);
        done.wait(lock, [&] { return busy == 0; });
    }
};
static Pool& pool() { static Pool p; return p; }

template <class F> static void parallel_rows(int n, int work_per_row, F f) {
    if ((long)n * work_per_row < 20000) { f(0, n); return; }
    pool().each([&](int k) { f((int)((long)n * k / kThreads), (int)((long)n * (k + 1) / kThreads)); });
}

[[noreturn]] static void fail(const string& why) { std::fprintf(stderr, "%s\n", why.c_str()); std::exit(1); }

// ------------------------------------------------------------------------------------------------
// 1. The factory files

// Everything printed on a layer becomes a shape: a polygon grown by a radius (discs, tracks, pads),
// or a filled region with its contours.
struct Shape {
    vector<Vec> pts;             // 1 point: disc. 2: rounded line. More: convex pad outline
    double r = 0;
    vector<vector<Vec>> region;  // filled region instead
    string net, pad;             // "/BUS", "J3.1"
};
struct Hole { Vec c; double r; bool plated, via; };
struct Board {
    string name;                     // of its files
    vector<vector<Shape>> copper;    // layer by layer, the top one first
    vector<Shape> silk, outline;
    vector<Hole> holes;
};

struct Aperture { char kind = 'C'; vector<double> v; };

static vector<double> numbers(const string& s) {
    vector<double> v;
    string t;
    for (char c : s + "X") {
        if (c == 'X') { if (!t.empty()) v.push_back(std::atof(t.c_str())); t.clear(); }
        else t += c;
    }
    return v;
}

static string read_file(const string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) fail("cannot read " + path);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static vector<Shape> read_gerber(const string& path) {
    const string text = read_file(path);
    vector<Shape> out;
    std::map<int, Aperture> apertures;
    Aperture now_ap;
    string net, pad;
    Vec at;
    int mode = 1;
    bool in_region = false;
    Shape reg;

    auto extended = [&](const string& w) {
        if (w.rfind("ADD", 0) == 0) {
            size_t p = 3;
            while (p < w.size() && std::isdigit((unsigned char)w[p])) p++;
            const int code = std::atoi(w.substr(3, p - 3).c_str());
            const size_t comma = w.find(',', p);
            const string name = w.substr(p, comma - p);
            Aperture a;
            a.v = numbers(w.substr(comma + 1));
            if (name == "C" || name == "R" || name == "O") a.kind = name[0];
            else if (name == "RoundRect") a.kind = 'Q';
            else if (name.rfind("Outline", 0) == 0) a.kind = 'P';   // corners, then an angle
            else fail("unknown aperture " + name);
            apertures[code] = a;
        } else if (w.rfind("TO.N,", 0) == 0) net = w.substr(5);
        else if (w.rfind("TO.P,", 0) == 0) {
            pad = w.substr(5);
            const size_t c = pad.find(',');
            pad = pad.substr(0, c) + "." + pad.substr(c + 1, pad.find(',', c + 1) - c - 1);
        } else if (w == "TD") { net.clear(); pad.clear(); }
        else if (w.rfind("FSLA", 0) == 0 && w != "FSLAX46Y46") fail("unexpected number format");
        else if (w == "LPC") fail("clear polarity is not used by this board");
    };
    auto flash = [&](Vec p) {
        Shape s;
        s.net = net;
        s.pad = pad;
        const auto& v = now_ap.v;
        if (now_ap.kind == 'C') { s.pts = {p}; s.r = v[0] / 2; }
        else if (now_ap.kind == 'R') {
            const double w = v[0] / 2, h = v[1] / 2;
            s.pts = {{p.x - w, p.y - h}, {p.x + w, p.y - h}, {p.x + w, p.y + h}, {p.x - w, p.y + h}};
        } else if (now_ap.kind == 'O') {
            const double w = v[0], h = v[1];
            s.r = std::min(w, h) / 2;
            const double dx = std::max(0.0, (w - h) / 2), dy = std::max(0.0, (h - w) / 2);
            s.pts = {{p.x - dx, p.y - dy}, {p.x + dx, p.y + dy}};
        } else if (now_ap.kind == 'P') {
            const double q = v.back() * kPi / 180;
            for (size_t i = 0; i + 2 < v.size(); i += 2)
                s.pts.push_back({p.x + v[i] * std::cos(q) - v[i + 1] * std::sin(q), p.y - v[i] * std::sin(q) - v[i + 1] * std::cos(q)});
        } else {
            s.r = v[0];
            for (int i = 0; i < 4; i++) s.pts.push_back({p.x + v[1 + 2 * i], p.y - v[2 + 2 * i]});
        }
        out.push_back(s);
    };
    auto move_to = [&](Vec to, Vec centre, int op) {
        vector<Vec> path{at};
        if (op == 1 && mode != 1) {  // an arc, as short straight pieces
            const Vec a = at - centre, b = to - centre;
            const double r = length(a);
            double a0 = std::atan2(a.y, a.x), a1 = std::atan2(b.y, b.x);
            const bool up = (mode == 2);  // y is flipped, so clockwise turns the angle up
            if (up && a1 <= a0 + 1e-9) a1 += 2 * kPi;
            if (!up && a1 >= a0 - 1e-9) a1 -= 2 * kPi;
            const int n = std::max(8, (int)(std::fabs(a1 - a0) * r / 0.1));
            for (int i = 1; i < n; i++) {
                const double q = a0 + (a1 - a0) * i / n;
                path.push_back({centre.x + r * std::cos(q), centre.y + r * std::sin(q)});
            }
        }
        path.push_back(to);
        if (in_region) {
            if (op == 2) reg.region.push_back({to});
            else for (size_t i = 1; i < path.size(); i++) reg.region.back().push_back(path[i]);
        } else if (op == 1) {
            for (size_t i = 1; i < path.size(); i++) {
                Shape s;
                s.net = net;
                s.r = now_ap.v[0] / 2;
                s.pts = {path[i - 1], path[i]};
                out.push_back(s);
            }
        } else if (op == 3) flash(to);
        at = to;
    };
    auto word = [&](const string& w) {
        if (w.empty() || w.rfind("G04", 0) == 0) return;
        if (w == "G01") mode = 1;
        else if (w == "G02") mode = 2;
        else if (w == "G03") mode = 3;
        else if (w == "G75" || w == "M02") return;
        else if (w == "G36") { in_region = true; reg = Shape{}; reg.net = net; }
        else if (w == "G37") { in_region = false; out.push_back(reg); }
        else if (w[0] == 'D') now_ap = apertures.at(std::atoi(w.c_str() + 1));
        else if (w[0] == 'X' || w[0] == 'Y') {
            double x = at.x, y = at.y, i = 0, j = 0;
            int op = 1;
            for (size_t p = 0; p < w.size();) {
                const char c = w[p++];
                size_t q = p;
                while (q < w.size() && (std::isdigit((unsigned char)w[q]) || w[q] == '-')) q++;
                const double v = std::atof(w.substr(p, q - p).c_str());
                if (c == 'X') x = v * 1e-6;
                else if (c == 'Y') y = -v * 1e-6;  // Gerber counts up, we count down
                else if (c == 'I') i = v * 1e-6;
                else if (c == 'J') j = -v * 1e-6;
                else if (c == 'D') op = (int)v;
                p = q;
            }
            move_to({x, y}, {at.x + i, at.y + j}, op);
        } else fail("unknown Gerber word " + w);
    };

    string w;
    bool ext = false, macro = false;
    for (char c : text) {
        if (c == '\n' || c == '\r') continue;
        if (c == '%') { ext = !ext; macro = false; w.clear(); }
        else if (c == '*') {
            if (ext) { if (w.rfind("AM", 0) == 0) macro = true; if (!macro) extended(w); }
            else word(w);
            w.clear();
        } else w += c;
    }
    return out;
}

static void read_drill(const string& path, bool plated, vector<Hole>& out) {
    std::istringstream in(read_file(path));
    std::map<string, double> tools;
    string line, tool;
    while (std::getline(in, line)) {
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t c = line.find('C'), y = line.find('Y');
        if (line[0] == 'T' && c != string::npos) tools[line.substr(0, c)] = std::atof(line.c_str() + c + 1);
        else if (line[0] == 'T') tool = line;
        else if (line[0] == 'X' && y != string::npos) {
            const double d = tools.at(tool);
            auto at = [&](size_t p) { return Vec{std::atof(line.c_str() + p + 1), -std::atof(line.c_str() + line.find('Y', p) + 1)}; };
            const size_t slot = line.find("G85");   // a slot, from here to there: a row of holes
            const Vec a = at(0), b = slot == string::npos ? a : at(slot + 3);
            const int n = (int)std::ceil(length(b - a) / 0.1);
            for (int i = 0; i <= n; i++) out.push_back({n ? Vec{a.x + (b.x - a.x) * i / n, a.y + (b.y - a.y) * i / n} : a, d / 2, plated, d < 0.5});
        }
    }
}

static Board read_board(const string& dir) {
    Board b;
    auto file = [&](const string& part, bool must = true) {   // KiCad's names: "<board>-F_Cu.gtl", or .gbr
        for (const auto& f : std::filesystem::directory_iterator(dir)) if (f.path().filename().string().find(part) != string::npos) return f.path().string();
        if (must) fail("no file " + part + " in " + dir);
        return string();
    };
    const string top = file("-F_Cu."), stem = std::filesystem::path(top).filename().string();
    b.name = stem.substr(0, stem.find("-F_Cu."));
    b.copper.push_back(read_gerber(top));
    for (int k = 1; !file(".g" + std::to_string(k), false).empty(); k++) b.copper.push_back(read_gerber(file(".g" + std::to_string(k))));
    b.copper.push_back(read_gerber(file("-B_Cu.")));
    b.silk = read_gerber(file("-F_Silkscreen."));
    b.outline = read_gerber(file("-Edge_Cuts."));
    read_drill(file("-PTH.drl"), true, b.holes);
    read_drill(file("-NPTH.drl"), false, b.holes);

    // The outline arrives as loose lines: chain them into contours, the board's edge and what is cut out of it.
    vector<Shape> lines = b.outline;
    Shape s;
    while (!lines.empty()) {
        vector<Vec> loop = lines[0].pts;
        lines.erase(lines.begin());
        while (length(loop.back() - loop[0]) > 1e-3) {
            bool found = false;
            for (size_t i = 0; i < lines.size() && !found; i++)
                for (int e = 0; e < 2 && !found; e++)
                    if (length(lines[i].pts[e] - loop.back()) < 1e-3) {
                        loop.push_back(lines[i].pts[1 - e]);
                        lines.erase(lines.begin() + i);
                        found = true;
                    }
            if (!found) fail("the board outline is not closed");
        }
        s.region.push_back(loop);
    }
    auto wide = [](const vector<Vec>& c) { double a = 1e9, e = -1e9; for (Vec p : c) { a = std::min(a, p.x); e = std::max(e, p.x); } return e - a; };
    std::stable_sort(s.region.begin(), s.region.end(), [&](const auto& a, const auto& c) { return wide(a) > wide(c); });
    b.outline = {s};
    return b;
}

// ------------------------------------------------------------------------------------------------
// Shapes to pixels. Each pixel keeps 16 sample points as bits, so overlapping shapes join exactly.

struct View { double x0, y0, scale; int w, h; };  // scale in pixels per mm
using Mask = vector<uint16_t>;

static double distance_to(const Shape& s, Vec p) {
    const size_t n = s.pts.size();
    if (n == 1) return length(p - s.pts[0]) - s.r;
    double best = 1e30;
    bool inside = n > 2;
    double turn = 0;
    for (size_t i = 0; i < (n == 2 ? 1 : n); i++) {
        const Vec a = s.pts[i], e = s.pts[(i + 1) % n] - a, q = p - a;
        const double t = std::clamp(dot(q, e) / std::max(1e-18, dot(e, e)), 0.0, 1.0);
        best = std::min(best, length({q.x - t * e.x, q.y - t * e.y}));
        if (n > 2) {
            const double cross = e.x * q.y - e.y * q.x;
            if (turn == 0) turn = cross;
            if (cross * turn < 0) inside = false;
        }
    }
    return (inside ? -best : best) - s.r;
}

static void draw(Mask& m, const View& v, const Shape& s) {
    auto px = [&](double x) { return (x - v.x0) * v.scale; };
    auto py = [&](double y) { return (y - v.y0) * v.scale; };
    if (!s.region.empty()) {  // even-odd filling, four sample rows a pixel
        for (const auto& c : s.region) {
            double lo = 1e30, hi = -1e30;
            for (Vec p : c) { lo = std::min(lo, py(p.y)); hi = std::max(hi, py(p.y)); }
            const int r0 = std::max(0, (int)std::floor(lo * 4)), r1 = std::min(v.h * 4 - 1, (int)std::ceil(hi * 4));
            vector<double> cut;
            for (int r = r0; r <= r1; r++) {
                const double y = (r + 0.5) / 4;
                cut.clear();
                for (size_t i = 0; i < c.size(); i++) {
                    const Vec a = c[i], b = c[(i + 1) % c.size()];
                    const double ay = py(a.y), by = py(b.y);
                    if ((ay <= y) != (by <= y)) cut.push_back(px(a.x) + (px(b.x) - px(a.x)) * (y - ay) / (by - ay));
                }
                std::sort(cut.begin(), cut.end());
                for (size_t i = 0; i + 1 < cut.size(); i += 2) {
                    const int a = std::max(0, (int)std::ceil(cut[i] * 4 - 0.5));
                    const int b = std::min(v.w * 4 - 1, (int)std::ceil(cut[i + 1] * 4 - 0.5) - 1);
                    for (int q = a; q <= b;) {
                        uint16_t& cell = m[(size_t)(r >> 2) * v.w + (q >> 2)];
                        if ((q & 3) == 0 && q + 3 <= b) { cell |= (uint16_t)(15u << ((r & 3) * 4)); q += 4; }
                        else { cell |= (uint16_t)(1u << ((r & 3) * 4 + (q & 3))); q++; }
                    }
                }
            }
        }
        return;
    }
    double x0 = 1e30, x1 = -1e30, y0 = 1e30, y1 = -1e30;
    for (Vec p : s.pts) {
        x0 = std::min(x0, p.x - s.r); x1 = std::max(x1, p.x + s.r);
        y0 = std::min(y0, p.y - s.r); y1 = std::max(y1, p.y + s.r);
    }
    const int ix0 = std::max(0, (int)std::floor(px(x0))), ix1 = std::min(v.w - 1, (int)std::floor(px(x1)));
    const int iy0 = std::max(0, (int)std::floor(py(y0))), iy1 = std::min(v.h - 1, (int)std::floor(py(y1)));
    const double reach = 0.72 / v.scale;
    for (int y = iy0; y <= iy1; y++)
        for (int x = ix0; x <= ix1; x++) {
            const Vec c{v.x0 + (x + 0.5) / v.scale, v.y0 + (y + 0.5) / v.scale};
            const double d = distance_to(s, c);
            uint16_t& cell = m[(size_t)y * v.w + x];
            if (d > reach) continue;
            if (d < -reach) { cell = 0xffff; continue; }
            for (int k = 0; k < 16; k++) {
                const Vec q{c.x + ((k & 3) - 1.5) / 4 / v.scale, c.y + ((k >> 2) - 1.5) / 4 / v.scale};
                if (distance_to(s, q) <= 0) cell |= (uint16_t)(1u << k);
            }
        }
}

template <class Keep> static vector<float> coverage(const vector<Shape>& shapes, const View& v, Keep keep) {
    Mask m((size_t)v.w * v.h, 0);
    for (const Shape& s : shapes) if (keep(s)) draw(m, v, s);
    vector<float> c(m.size());
    for (size_t i = 0; i < m.size(); i++) c[i] = (float)__builtin_popcount(m[i]) / 16.0f;
    return c;
}

// ------------------------------------------------------------------------------------------------
// 3. The solver. Cells carry a voltage; neighbours exchange current g (Va - Vb).

struct Level {
    int nx = 0, ny = 0, nl = 0;       // index (layer * ny + y) * nx + x
    vector<float> gx, gy, gz, inv;    // to the right, down, to the layer below; 1 / sum
    vector<float> x, b, r;
};

static void finish(Level& L) {
    const int nx = L.nx, n = nx * L.ny, all = L.nl * n;
    L.inv.assign(all, 0);
    for (int i = 0; i < all; i++) {
        const int c = i % n;
        float d = L.gx[i] + L.gy[i];
        if (i + n < all) d += L.gz[i];
        if (i >= n) d += L.gz[i - n];
        if (c % nx) d += L.gx[i - 1];
        if (c >= nx) d += L.gy[i - nx];
        L.inv[i] = d > 0 ? 1 / d : 0;
    }
    L.x.assign(all, 0);
    L.b.assign(all, 0);
    L.r.assign(all, 0);
}

// Sum of g * neighbour for one cell of a layer. Edges of the grid carry g = 0, and reads stay inside.
template <class T> static inline T pull(const Level& L, const T* v, int l, int c) {
    const int nx = L.nx, n = nx * L.ny, i = l * n + c;
    T s = L.gx[i] * v[i + (L.gx[i] > 0)] + L.gy[i] * v[i + (L.gy[i] > 0 ? nx : 0)];
    if (l + 1 < L.nl) s += L.gz[i] * v[i + n];
    if (l) s += L.gz[i - n] * v[i - n];
    if (c % nx) s += L.gx[i - 1] * v[i - 1];
    if (c >= nx) s += L.gy[i - nx] * v[i - nx];
    return s;
}

static void smooth(Level& L, int colour) {
    const int nx = L.nx, ny = L.ny, n = nx * ny;
    parallel_rows(ny, L.nl * nx, [&](int y0, int y1) {
        for (int l = 0; l < L.nl; l++)
            for (int y = y0; y < y1; y++)
                for (int x = (y + l + colour) & 1; x < nx; x += 2) {
                    const int c = y * nx + x, i = l * n + c;
                    if (L.inv[i] > 0) L.x[i] = (L.b[i] + pull(L, L.x.data(), l, c)) * L.inv[i];
                }
    });
}

static vector<Level> build_levels(Level fine) {
    finish(fine);
    vector<Level> all{std::move(fine)};
    while (std::max(all.back().nx, all.back().ny) > 6) {
        const Level& f = all.back();
        Level c;
        c.nx = (f.nx + 1) / 2;
        c.ny = (f.ny + 1) / 2;
        c.nl = f.nl;
        const int fn = f.nx * f.ny, cn = c.nx * c.ny;
        c.gx.assign(c.nl * cn, 0);
        c.gy.assign(c.nl * cn, 0);
        c.gz.assign((c.nl - 1) * cn, 0);
        for (int l = 0; l < f.nl; l++)
            for (int y = 0; y < f.ny; y++)
                for (int x = 0; x < f.nx; x++) {
                    const int i = l * fn + y * f.nx + x, k = l * cn + (y / 2) * c.nx + x / 2;
                    if (x & 1) c.gx[k] += 0.5f * f.gx[i];  // two in parallel, each twice as long
                    if (y & 1) c.gy[k] += 0.5f * f.gy[i];
                    if (l + 1 < f.nl) c.gz[k] += f.gz[i];
                }
        finish(c);
        all.push_back(std::move(c));
    }
    return all;
}

static void vcycle(vector<Level>& all, size_t k) {
    Level& L = all[k];
    std::fill(L.x.begin(), L.x.end(), 0.0f);
    if (k + 1 == all.size()) {
        for (int s = 0; s < 40; s++) { smooth(L, 0); smooth(L, 1); }
        for (int s = 0; s < 40; s++) { smooth(L, 1); smooth(L, 0); }
        return;
    }
    Level& C = all[k + 1];
    const int nx = L.nx, ny = L.ny, n = nx * ny, cn = C.nx * C.ny;
    for (int s = 0; s < 2; s++) { smooth(L, 0); smooth(L, 1); }
    parallel_rows(C.ny, 4 * L.nl * C.nx, [&](int y0, int y1) {
        for (int l = 0; l < L.nl; l++)
            for (int cy = y0; cy < y1; cy++) {
                float* row = &C.b[l * cn + cy * C.nx];
                std::fill(row, row + C.nx, 0.0f);
                for (int y = 2 * cy; y < std::min(ny, 2 * cy + 2); y++)
                    for (int x = 0; x < nx; x++) {
                        const int c = y * nx + x, i = l * n + c;
                        if (L.inv[i] > 0) row[x >> 1] += L.b[i] - L.x[i] / L.inv[i] + pull(L, L.x.data(), l, c);
                    }
            }
    });
    vcycle(all, k + 1);
    parallel_rows(ny, L.nl * nx, [&](int y0, int y1) {
        for (int l = 0; l < L.nl; l++)
            for (int y = y0; y < y1; y++)
                for (int x = 0; x < nx; x++) {
                    const int i = l * n + y * nx + x;
                    if (L.inv[i] > 0) L.x[i] += C.x[l * cn + (y >> 1) * C.nx + (x >> 1)];
                }
    });
    for (int s = 0; s < 2; s++) { smooth(L, 1); smooth(L, 0); }
}

static double inner(const vector<double>& a, const vector<double>& b) {
    double part[kThreads] = {};
    pool().each([&](int k) {
        double s = 0;
        for (size_t i = a.size() * k / kThreads, e = a.size() * (k + 1) / kThreads; i < e; i++) s += a[i] * b[i];
        part[k] = s;
    });
    double s = 0;
    for (double p : part) s += p;
    return s;
}

struct Solution { vector<double> v; int rounds = 0; double residual = 0; };

static Solution solve(vector<Level>& all, const vector<double>& b) {
    Level& L = all[0];
    const int nx = L.nx, ny = L.ny, n = nx * ny;
    const size_t N = L.nl * (size_t)n;
    vector<double> x(N, 0), r = b, z(N), p(N, 0), q(N);
    const double b2 = std::sqrt(inner(b, b));
    double rz_old = 1;
    Solution out;
    if (b2 == 0) { out.v = x; return out; }   // nothing flows
    for (int it = 1; it <= 300; it++) {
        for (size_t i = 0; i < N; i++) L.b[i] = (float)r[i];
        vcycle(all, 0);
        for (size_t i = 0; i < N; i++) z[i] = L.x[i];
        const double rz = inner(r, z), beta = it == 1 ? 0 : rz / rz_old;
        rz_old = rz;
        parallel_rows(ny, L.nl * nx, [&](int y0, int y1) {
            for (int l = 0; l < L.nl; l++)
                for (int i = l * n + y0 * nx; i < l * n + y1 * nx; i++) p[i] = z[i] + beta * p[i];
        });
        parallel_rows(ny, L.nl * nx, [&](int y0, int y1) {  // q = A p
            for (int l = 0; l < L.nl; l++)
                for (int y = y0; y < y1; y++)
                    for (int x1 = 0; x1 < nx; x1++) {
                        const int c = y * nx + x1, i = l * n + c;
                        if (!(L.inv[i] > 0)) { q[i] = 0; continue; }
                        double s = L.gx[i] * (p[i] - p[i + (L.gx[i] > 0)]) + L.gy[i] * (p[i] - p[i + (L.gy[i] > 0 ? nx : 0)]);
                        if (l + 1 < L.nl) s += L.gz[i] * (p[i] - p[i + n]);
                        if (l) s += L.gz[i - n] * (p[i] - p[i - n]);
                        if (x1) s += L.gx[i - 1] * (p[i] - p[i - 1]);
                        if (y) s += L.gy[i - nx] * (p[i] - p[i - nx]);
                        q[i] = s;
                    }
        });
        const double alpha = rz / inner(p, q);
        for (size_t i = 0; i < N; i++) { x[i] += alpha * p[i]; r[i] -= alpha * q[i]; }
        out.rounds = it;
        out.residual = std::sqrt(inner(r, r)) / b2;
        if (out.residual < 1e-9) break;
    }
    out.v = std::move(x);
    return out;
}

// ------------------------------------------------------------------------------------------------
// 2. One net on the grid, and what flows in it

constexpr double kCopper = 5.8e7;         // S/m at 20 C
constexpr double kOunce = 35e-6;          // m, the thickness of an outer layer
constexpr double kPlating = 18e-6;        // m, on the wall of a via
constexpr double kPin = 1.5e7;            // S/m, solder and brass leg in a component hole

// The board from the side, in m: the copper of each layer, and from the middle of one to the middle of the next.
struct Stack { vector<double> copper, gap; };

struct Copper {
    string net;
    double h = 0, x0 = 0, y0 = 0;   // cell size and corner, mm
    int nx = 0, ny = 0, nl = 0;
    vector<double> sheet;           // S per square, of each layer
    vector<float> fill;             // share of the cell that is copper (6.2 where a leg fills the hole)
    vector<float> gz;               // conductance to the layer below
    vector<uint8_t> leg;            // cell lies in a soldered hole
    vector<vector<int>> cells;      // of each pin
    vector<Level> levels;
};

struct Flow {
    vector<float> fx, fy, fz;       // amps through the right, lower and inner face of each cell
    vector<double> v;
    vector<double> at;              // mean voltage of each pin
    int rounds = 0;
    double residual = 0;
};

static void ready(Copper& c) {
    Level L;
    L.nx = c.nx;
    L.ny = c.ny;
    L.nl = c.nl;
    const int N = c.nx * c.ny;
    L.gx.assign(c.nl * N, 0);
    L.gy.assign(c.nl * N, 0);
    L.gz = c.gz;
    for (int i = 0; i < c.nl * N; i++) {
        const int x = i % N % c.nx, y = i % N / c.nx;
        const double sheet = c.sheet[i / N];
        auto join = [&](float a, float b) { return a > 0 && b > 0 ? (float)(sheet * 2 * a * b / (a + b)) : 0.0f; };
        if (x + 1 < c.nx) L.gx[i] = join(c.fill[i], c.fill[i + 1]);
        if (y + 1 < c.ny) L.gy[i] = join(c.fill[i], c.fill[i + c.nx]);
    }
    c.levels = build_levels(L);
}

// What flows when `b` amps are put into each cell.
static Flow push(Copper& c, const vector<double>& b) {
    Solution s = solve(c.levels, b);
    const Level& L = c.levels[0];
    const int N = c.nx * c.ny, all = c.nl * N;
    Flow f;
    f.v = std::move(s.v);
    f.rounds = s.rounds;
    f.residual = s.residual;
    f.fx.assign(all, 0);
    f.fy.assign(all, 0);
    f.fz.assign(all - N, 0);
    for (int i = 0; i < all; i++) {
        if (L.gx[i] > 0) f.fx[i] = (float)(L.gx[i] * (f.v[i] - f.v[i + 1]));
        if (L.gy[i] > 0) f.fy[i] = (float)(L.gy[i] * (f.v[i] - f.v[i + c.nx]));
        if (i + N < all && c.gz[i] > 0) f.fz[i] = (float)(c.gz[i] * (f.v[i] - f.v[i + N]));
    }
    for (const auto& pin : c.cells) {
        double sum = 0;
        for (int i : pin) sum += f.v[i];
        f.at.push_back(sum / pin.size());
    }
    return f;
}

// Current enters and leaves evenly over the soldered leg, or over a surface-mount pad.
static vector<double> spread(const Copper& c, const vector<double>& amps) {
    vector<double> b(c.nl * (size_t)c.nx * c.ny, 0);
    for (size_t k = 0; k < amps.size(); k++) for (int i : c.cells[k]) b[i] += amps[k] / c.cells[k].size();
    return b;
}

// A pin is a pad ("J3.1"), or several that share its current evenly ("J1.A1 J1.B1").
static Copper lay(const Board& board, const Stack& stack, const string& net, const vector<string>& pins, double h) {
    Copper n;
    n.net = net;
    n.h = h;
    n.nl = (int)board.copper.size();
    if (stack.copper.size() != board.copper.size()) fail("this board has another number of layers");
    for (double t : stack.copper) n.sheet.push_back(kCopper * t);
    // The part of the board this net covers, plus a cell all round.
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    auto grow = [&](Vec p, double r) {
        x0 = std::min(x0, p.x - r); y0 = std::min(y0, p.y - r);
        x1 = std::max(x1, p.x + r); y1 = std::max(y1, p.y + r);
    };
    auto mine = [&](const Shape& s) { return s.net == net; };
    for (const auto& layer : board.copper)
        for (const Shape& s : layer) if (mine(s)) {
            for (Vec p : s.pts) grow(p, s.r);
            for (const auto& c : s.region) for (Vec p : c) grow(p, 0);
        }
    n.x0 = (std::floor(x0 / h) - 1) * h;
    n.y0 = (std::floor(y0 / h) - 1) * h;
    n.nx = (int)std::ceil((x1 - n.x0) / h) + 1;
    n.ny = (int)std::ceil((y1 - n.y0) / h) + 1;
    const int N = n.nx * n.ny;
    const View view{n.x0, n.y0, 1 / h, n.nx, n.ny};
    for (const auto& layer : board.copper) {
        const vector<float> one = coverage(layer, view, mine);
        n.fill.insert(n.fill.end(), one.begin(), one.end());
    }
    n.leg.assign(N, 0);
    n.gz.assign((n.nl - 1) * (size_t)N, 0);

    auto near = [&](Vec c, double r, auto f) {
        for (int y = std::max(0, (int)((c.y - r - n.y0) / h) - 1); y <= std::min(n.ny - 1, (int)((c.y + r - n.y0) / h) + 1); y++)
            for (int x = std::max(0, (int)((c.x - r - n.x0) / h) - 1); x <= std::min(n.nx - 1, (int)((c.x + r - n.x0) / h) + 1); x++)
                f(y * n.nx + x, length({n.x0 + (x + 0.5) * h - c.x, n.y0 + (y + 0.5) * h - c.y}));
    };
    // Does a pad of this net sit on the hole? Then the hole belongs to it.
    auto owns = [&](const Hole& o) {
        for (const Shape& s : board.copper[0])  // two points without a pad name: a track
            if (mine(s) && s.region.empty() && (s.pts.size() != 2 || !s.pad.empty()) && distance_to(s, o.c) < 0) return true;
        return false;
    };
    for (const Hole& o : board.holes) {
        if (!o.plated || !owns(o)) continue;
        if (o.via) {  // empty, with a plated wall that joins the layers
            near(o.c, o.r + 2 * h, [&](int c, double d) {
                for (int l = 0; l < n.nl; l++) n.fill[l * N + c] *= (float)std::clamp((d - o.r) / h + 0.5, 0.0, 1.0);
            });
            for (int l = 0; l + 1 < n.nl; l++) {
                vector<int> wall;
                near(o.c, o.r + 2 * h, [&](int c, double d) {
                    if (d >= o.r && d < o.r + 1.5 * h && n.fill[l * N + c] > 0 && n.fill[(l + 1) * N + c] > 0) wall.push_back(l * N + c);
                });
                if (wall.empty()) fail("a via of " + net + " touches no copper on layer " + std::to_string(l + 1) + " or the next");
                const double g = kCopper * kPi * 2 * o.r * 1e-3 * kPlating / stack.gap[l];
                for (int i : wall) n.gz[i] += (float)(g / wall.size());
            }
        } else {      // filled by the leg and solder: each layer gets the half of the board next to it
            near(o.c, o.r, [&](int c, double d) {
                if (d > o.r) return;
                n.leg[c] = 1;
                for (int l = 0; l < n.nl; l++) {
                    const double part = (l ? stack.gap[l - 1] / 2 : 0) + (l + 1 < n.nl ? stack.gap[l] / 2 : 0);
                    n.fill[l * N + c] = (float)(kPin * part / n.sheet[l]);
                    if (l + 1 < n.nl) n.gz[l * N + c] = (float)(kPin * h * h * 1e-6 / stack.gap[l]);
                }
            });
        }
    }
    for (const string& pin : pins) {
        vector<int> cells;
        std::istringstream names(pin);
        for (string name; names >> name;) {
            const size_t before = cells.size();
            for (int l : {0, n.nl - 1}) {   // parts sit on top or underneath; a leg in a hole is found on top
                if (cells.size() > before) break;
                for (const Shape& s : board.copper[l]) {
                    if (s.pad != name || !mine(s)) continue;
                    const Hole* hole = nullptr;
                    for (const Hole& o : board.holes) if (o.plated && !o.via && distance_to(s, o.c) < 0) hole = &o;
                    if (hole) near(hole->c, hole->r, [&](int c, double d) { if (d <= hole->r) cells.push_back(c); });
                    else for (int y = 0; y < n.ny; y++) for (int x = 0; x < n.nx; x++)
                        if (n.fill[l * N + y * n.nx + x] > 0 && distance_to(s, {n.x0 + (x + 0.5) * h, n.y0 + (y + 0.5) * h}) < 0) cells.push_back(l * N + y * n.nx + x);   // not in the hole of a via
                }
            }
            if (cells.size() == before) fail("no pad " + name);
        }
        n.cells.push_back(cells);
    }
    ready(n);
    return n;
}

// Current that crosses the border of a pin, summed from the solved field.
static double measured(const Copper& n, const Flow& f, int pin) {
    const int N = n.nx * n.ny, all = n.nl * N;
    vector<uint8_t> in(all, 0);
    for (int i : n.cells[pin])
        if (n.leg[i % N]) for (int l = 0; l < n.nl; l++) in[l * N + i % N] = 1;   // a leg goes through all layers
        else in[i] = 1;
    double s = 0;
    for (int i = 0; i < all; i++) {
        if (f.fx[i] != 0 && in[i] != in[i + 1]) s += in[i] ? f.fx[i] : -f.fx[i];
        if (f.fy[i] != 0 && in[i] != in[i + n.nx]) s += in[i] ? f.fy[i] : -f.fy[i];
        if (i + N < all && f.fz[i] != 0 && in[i] != in[i + N]) s += in[i] ? f.fz[i] : -f.fz[i];
    }
    return s;
}

// ------------------------------------------------------------------------------------------------
// 3. The boards: which pin carries what, and where the wires are drawn. Another board, made in KiCad, needs another
//    function like those below, a line in `plan`, and nothing else.

using Amps = vector<double>;     // one number for each load

struct Pin { string name; Amps on, off; };   // amps into the copper, per unit of each load: while a switch conducts, and while it doesn't
struct Net {
    string name;
    bool back;                   // the return
    vector<Pin> pins;            // the last one is the reference
    double h;                    // our cells, mm
    int coarse;                  // how many of them make one of the page's
    double unit;                 // the smallest current in the page's file, A
};

// Drawn, not solved: the wires at the terminals, and the way through the parts, so that the eye can follow it.
struct Way {
    vector<Vec> route;            // in the direction of the current, in the Gerbers' coordinates
    Amps amps;
    bool back;
    double spread, soak, light;   // mm to each side; mm over which strands join and leave; brightness
    int open;                     // which end hangs in the air: -1 the first, 1 the last, 0 none
};
struct Label { string text; Vec at; int side; };   // side: 1 ends at the point, -1 starts there
struct Stretch { string net, from, to; };
struct Loss { string what; vector<Stretch> way; };   // voltage lost in the copper on a way
struct Setting { string name; Amps set; };

struct Plan {
    Stack stack;
    vector<Net> nets;
    Amps input;                  // A drawn from the supply, per unit of each load
    Amps most;                   // the loads at their fullest
    double duty = 1;             // share of the time in which the switch conducts
    double drawn = 1;            // amperes in the picture for each real one: a board with little current would look dark
    bool sides = false;          // the return is drawn by side (two layers), or all layers added up
    vector<Way> ways;
    vector<Label> labels;
    vector<Vec> left_out;        // print that isn't drawn
    vector<string> lamps;        // parts that shine, one for each load
    double dark = 0;             // what a lamp takes when it doesn't
    double unit = 1;             // A for each unit of a load
    vector<Loss> lost;
    vector<Setting> settings;    // solved again without the sums, as a check
};

static vector<Vec> bow(Vec a, double drop, Vec b, double depth) {   // from a, half a turn, to b
    vector<Vec> p{a};
    for (int i = 0; i <= 24; i++) {
        const double q = kPi * i / 24;
        p.push_back({(a.x + b.x) / 2 + (a.x - b.x) / 2 * std::cos(q), a.y + drop + depth * std::sin(q)});
    }
    p.push_back(b);
    return p;
}

// The 24 V fan controller. Two loads can be set: the fan, and the 5 V output. The regulator is taken at 24 V in, with the
// duty from the design notes: D = (5 + 0.85) / (BUS - 1.4 + 0.85), BUS = 24 - 0.85. Its switch U1 carries the coil's
// current for the share D of the time, the diode D2 for the rest. So the board draws the fan's current plus D times the 5 V current.
static Plan fan_controller() {
    const double D = (5 + 0.85) / (24 - 0.85 - 1.4 + 0.85);
    const Amps none{0, 0}, fan{1, 0}, out{0, 1}, in{1, D}, from_fan{-1, 0}, from_out{0, -1}, from_in{-1, -D};
    // Between the pulses C1 and C2 fill up; during them they help out, half each.
    const Amps give{0, (1 - D) / 2}, take{0, -D / 2}, give_back{0, -give[1]}, take_back{0, -take[1]};
    Plan p;
    p.stack = {{kOunce, kOunce}, {1.6e-3}};
    p.input = in;
    p.most = {3, 3};
    p.duty = D;
    p.sides = true;
    auto supply = [&](const string& name, const vector<Pin>& pins) { p.nets.push_back({name, false, pins, 0.05, 2, 5e-5}); };
    supply("/RAW", {{"J1.1", in, in}, {"F1.1", from_in, from_in}});
    supply("/FUSED", {{"F1.2", in, in}, {"D1.2", from_in, from_in}});
    supply("/BUS", {{"C1.1", give, take}, {"C2.1", give, take}, {"J3.1", from_fan, from_fan}, {"U1.1", from_out, none}, {"D1.1", in, in}});
    supply("/FAN-", {{"J3.2", fan, fan}, {"Q1.2", from_fan, from_fan}});
    supply("/SW", {{"U1.2", out, none}, {"D2.1", none, out}, {"L1.1", from_out, from_out}});
    supply("/5V", {{"L1.2", out, out}, {"J2.1", from_out, from_out}});
    p.nets.push_back({"/GND", true, {{"Q1.3", fan, fan}, {"J2.2", out, out}, {"C1.2", give_back, take_back}, {"C2.2", give_back, take_back}, {"D2.2", none, from_out}, {"J1.2", from_in, from_in}}, 0.05, 4, 1e-5});

    vector<Vec> coil{{122.0, 91}, {125.4, 91}};   // L1: four turns, as in the drawing symbol
    for (int i = 0; i <= 160; i++) {
        const double q = i / 160.0, a = 2 * kPi * 4 * q, big = 2.1;
        coil.push_back({126.0 + 10.0 * q + big * std::sin(a), 91 - big * (1 - std::cos(a))});
    }
    coil.push_back({136.6, 91});
    coil.push_back({140.0, 91});
    const Amps on{0, D}, off{0, 1 - D};
    const double reach = 21.5, wide = 0.72;
    auto wire = [&](Vec pin, double side, bool leaves) {
        const Vec far{pin.x + side * reach, pin.y};
        return leaves ? vector<Vec>{pin, far} : vector<Vec>{far, pin};
    };
    p.ways = {
        {wire({84.85, 72}, -1, false), in, false, wide, 0.45, 0.50, -1},   // J1, 24 V in
        {wire({84.85, 77}, -1, true), in, true, wide, 0.45, 0.36, 1},
        {wire({84.85, 94}, -1, true), fan, false, wide, 0.45, 0.50, 1},    // J3, the fan
        {wire({84.85, 99}, -1, false), fan, false, wide, 0.45, 0.50, -1},
        {wire({151, 76}, 1, true), out, false, wide, 0.45, 0.50, 1},       // J2, 5 V out
        {wire({151, 71}, 1, false), out, true, wide, 0.45, 0.36, -1},
        {{{90.75, 70}, {97.25, 70}}, in, false, 0.95, 1.7, 0.22, 0},                          // F1
        {{{92.76, 63.8}, {108, 63.8}}, in, false, 0.40, 0.5, 0.12, 0},                        // D1
        {bow({114.6, 80.3}, -5.6, {116.3, 80.3}, -1.0), on, false, 0.30, 3.0, 0.20, 0},       // U1, pin 1 to pin 2
        {{{116.3, 90.08}, {116.3, 85}}, off, false, 0.35, 0.4, 0.12, 0},                      // D2
        {coil, out, false, 0.32, 2.6, 0.075, 0},                                              // L1
        {bow({105.46, 101}, 0.9, {102.92, 101}, 1.0), fan, false, 0.30, 0.3, 0.10, 0},        // Q1, drain to source
    };
    p.labels = {{"24 V in", {78.4, 74.5}, 1}, {"Fan", {78.4, 96.5}, 1}, {"5 V out", {157.6, 73.5}, -1}};
    // The triangles that mark pin 1 of J1, J2 and J3 lie on glowing copper and would read as arrows, two of them
    // against the current.
    p.left_out = {{80.6, 72}, {80.6, 94}, {155.25, 76}};
    p.lost = {{"to the fan and back", {{"/RAW", "J1.1", "F1.1"}, {"/FUSED", "F1.2", "D1.2"}, {"/BUS", "D1.1", "J3.1"}, {"/FAN-", "J3.2", "Q1.2"}, {"/GND", "Q1.3", "J1.2"}}}};
    p.settings = {{"1.5 A, 2 A", {1.5, 2}}, {"0 A, 2 A", {0, 2}}, {"3 A, 3 A", {3, 3}}, {"0.7 A, 0.4 A", {0.7, 0.4}}, {"3 A, 0 A", {3, 0}}};
    return p;
}

// The CO2 light. Its loads are the 21 lights of the dial, in mA. Which light gets how much is up to the firmware:
// lights.c asks it. Only the dial's own current is here, on its way from the USB plug and back. The radio and the
// sensor take theirs besides.
static Plan co2_light() {
    constexpr int kLights = 21;
    constexpr double kIdle = 0.5;                        // mA, a light that is dark (SK6805-EC20 p.6)
    constexpr double kFull = 5 * 285 / 255.0 + kIdle;    // mA, a green light: colours 255 and 30, each 5 mA at 255 (p.6)
    constexpr double kShared = 5 * 95 / 255.0 + kIdle;   // mA, with all 21 in red: the firmware's 50 mA, shared out
    auto each = [](int from, int to, double lit, double other) {
        Amps a;
        for (int k = 0; k < kLights; k++) a.push_back(k >= from && k < to ? lit : other);
        return a;
    };
    const Amps in = each(0, kLights, 1, 1), from_in = each(0, kLights, -1, -1);
    Plan p;
    p.stack = {{kOunce, 15.2e-6, 15.2e-6, kOunce}, {0.2355e-3, 1.0802e-3, 0.2355e-3}};   // JLC04161H-7628, from the design notes
    p.input = in;
    p.most = each(0, kLights, kFull, 0);
    p.drawn = 0.04;                                      // A for each mA: 40 times what flows
    p.dark = kIdle;
    p.unit = 1e-3;                                       // the lights are set in mA
    const string plug = "J1.A4 J1.A9 J1.B4 J1.B9", plug_back = "J1.A1 J1.A12 J1.B1 J1.B12";
    p.nets = {
        {"/Power/VBUS_IN", false, {{plug, in, in}, {"F1.1", from_in, from_in}}, 0.05, 2, 1e-4},
        {"VBUS", false, {{"F1.2", in, in}, {"U8.1", from_in, from_in}}, 0.05, 2, 1e-4},
        {"5V", false, {{"U8.6", in, in}, {"U5.1", from_in, from_in}}, 0.05, 4, 1e-4},
        {"5V_LED", false, {}, 0.05, 4, 5e-4},
        {"GND", true, {}, 0.1, 4, 5e-4},
    };
    for (int k = 0; k < kLights; k++) {
        const string name = "D" + std::to_string(k + 1);
        const Amps into = each(k, k + 1, 1, 0), out = each(k, k + 1, -1, 0);
        p.lamps.push_back(name);
        p.nets[3].pins.push_back({name + ".3", out, out});
        p.nets[4].pins.push_back({name + ".1", into, into});
    }
    p.nets[3].pins.push_back({"U5.6", in, in});
    p.nets[4].pins.push_back({plug_back, from_in, from_in});
    // The plug's contacts, on both sides of it: 5 V in, ground out.
    const Amps half = each(0, kLights, p.drawn / 2, 0), whole = each(0, kLights, p.drawn, 0);
    const double far = -36.8, contacts = -24.1;
    for (double side : {-1.0, 1.0}) {
        p.ways.push_back({{{2.4 * side, far}, {2.4 * side, contacts}}, half, false, 0.24, 0.3, 0.5, -1});
        p.ways.push_back({{{3.2 * side, contacts}, {3.2 * side, far}}, half, true, 0.24, 0.3, 0.36, 1});
    }
    p.ways.push_back({{{-5, -20.8}, {-7.8, -20.8}}, whole, false, 0.6, 0.5, 0.22, 0});          // F1
    p.ways.push_back({{{-11.4, -19.25}, {-14, -19.25}}, whole, false, 0.22, 0.5, 0.15, 0});     // U8
    p.ways.push_back({{{-22.7, -6.35}, {-25.3, -6.35}}, whole, false, 0.22, 0.5, 0.15, 0});     // U5
    p.labels = {{"5 V from USB", {4.7, -33.9}, -1}};
    p.lost = {{"from U5 to D1", {{"5V_LED", "U5.6", "D1.3"}}}, {"from U5 to D21", {{"5V_LED", "U5.6", "D21.3"}}}};
    p.settings = {{"1 light", each(0, 1, kFull, kIdle)}, {"7 lights", each(0, 7, kFull, kIdle)}, {"21 lights", each(0, 21, kShared, kIdle)}};
    return p;
}

// Fern, the plant monitor. It has two states, and the loads are the battery's current in each: awake, when the design
// counts everything into the radio module, and asleep, when the current goes many small ways. A third load only lights
// D1, whose current is part of what the board takes awake. Which state lasts how long is up to the page.
static Plan fern() {
    // Asleep, uA, from the design notes: three sets of resistors at 4.2 V, and what the chips take. The notes count 30 more
    // as a reserve for the battery, the flash and leakage. Nobody knows where on the board that flows, so it isn't here.
    constexpr double kGate = 8.9, kSense = 4.2, kDivider = 2.1, kRegulator = 4.1, kCharger = 2, kClamp = 2, kModule = 5, kAir = 1, kLight = 0.5;
    constexpr double kSleepers = kModule + kAir + kLight, kBattery = kGate + kDivider + kRegulator + kSleepers + kCharger + kClamp, kAll = kBattery + kSense;
    constexpr double kSending = 0.345, kBrighter = 5000;   // A at the most; and how much stronger the page draws the sleep
    // Shares of the battery's current: awake, asleep.
    auto flows = [&](double awake, double asleep) { return Amps{0, awake, asleep / kAll}; };
    auto pin = [&](const string& name, double awake, double asleep) { return Pin{name, flows(awake, asleep), flows(awake, asleep)}; };
    Plan p;
    p.stack = {{kOunce, kOunce}, {1.545e-3}};              // from the KiCad board: 1.51 mm between the copper of the two sides
    p.input = flows(1, kAll);
    p.most = {1, kSending, kAll * 1e-6 * kBrighter};
    p.drawn = 8;                                           // times what flows: 345 mA would look dark beside the fan controller's 2 A
    p.lamps = {"D1"};
    auto supply = [&](const string& name, const vector<Pin>& pins) { p.nets.push_back({name, false, pins, 0.05, 2, 5e-5}); };
    supply("/RAW", {pin("R18.1", 0, -kSense), pin("Q1.3", -1, -kBattery), pin("J2.1", 1, kAll)});
    supply("/BAT", {pin("R17.1", 0, -kGate), pin("R15.1", 0, -kDivider), pin("U2.3", 0, -kCharger), pin("D3.1", 0, -kClamp),
                    pin("U3.1", -1, -kRegulator - kSleepers), pin("Q1.2", 1, kBattery)});
    supply("/V33", {pin("U1.1", -1, -kModule), pin("U4.3", 0, -kAir), pin("U5.2", 0, -kLight), pin("U3.5", 1, kSleepers)});
    supply("/REV", {pin("R17.2", 0, kGate), pin("Q2.3", 0, -kGate)});
    supply("/VBAT_ADC", {pin("R15.2", 0, kDivider), pin("R16.1", 0, -kDivider)});
    // Most of the module's current comes out at the large pad underneath it, the rest at its ground pin: 300 and 45 mA is a guess.
    const double pad = 300 / 345.0;
    p.nets.push_back({"/GND", true, {pin("U1.19", pad, kModule), pin("U1.9", 1 - pad, 0), pin("Q2.2", 0, kGate), pin("R18.2", 0, kSense), pin("R16.2", 0, kDivider),
        pin("U3.2", 0, kRegulator), pin("U2.2", 0, kCharger), pin("D3.2", 0, kClamp), pin("U4.4", 0, kAir), pin("U5.3", 0, kLight), pin("J2.2", -1, -kAll)}, 0.05, 6, 1e-4});

    auto at = [](double x, double y) { return Vec{x, y - 55}; };   // from the top left corner, as in KiCad
    auto way = [&](vector<Vec> route, double awake, double asleep, bool back, double spread, double soak, double light, int open) {
        Amps amps = flows(awake * p.drawn, asleep * p.drawn);
        p.ways.push_back({route, amps, back, spread, soak, light, open});
    };
    way({at(47.5, 37), at(30.95, 37)}, 1, kAll, false, 0.55, 0.45, 0.5, -1);      // J2, the battery
    way({at(30.95, 35), at(47.5, 35)}, 1, kAll, true, 0.55, 0.45, 0.36, 1);
    way({at(27.24, 36), at(25.36, 36.95)}, 1, kBattery, false, 0.3, 0.3, 0.2, 0);                 // Q1
    way({at(15.14, 23.95), at(12.86, 23.95)}, 1, kSleepers, false, 0.22, 0.4, 0.2, 0);            // U3
    way({at(24.77, 33.3), at(26.43, 33.3)}, 0, kGate, false, 0.3, 0.3, 0.3, 0);                   // R17
    way({at(25.36, 40.5), at(27.24, 39.55)}, 0, kGate, false, 0.22, 0.3, 0.3, 0);                 // Q2
    way({at(30.82, 41.8), at(29.18, 41.8)}, 0, kSense, false, 0.3, 0.3, 0.3, 0);                  // R18
    way({at(24.97, 15.6), at(26.62, 15.6)}, 0, kDivider, false, 0.3, 0.3, 0.3, 0);                // R15
    way({at(26.62, 17.3), at(24.97, 17.3)}, 0, kDivider, false, 0.3, 0.3, 0.3, 0);                // R16
    p.labels = {{"Battery", at(39.8, 32.6), -1}};
    p.lost = {{"on RAW, from J2 to Q1", {{"/RAW", "J2.1", "Q1.3"}}}, {"on BAT, from Q1 to U3", {{"/BAT", "Q1.2", "U3.1"}}},
              {"on 3.3 V, from U3 to U1", {{"/V33", "U3.5", "U1.1"}}}, {"in the ground, from U1 to J2", {{"/GND", "U1.19", "J2.2"}}}};
    p.settings = {{"awake", {0, kSending, 0}}, {"asleep", {0, 0, kAll * 1e-6}}};
    return p;
}

static Plan plan(const Board& board) {   // known by the name of its files
    if (board.name == "fan") return fan_controller();
    if (board.name == "air-dial") return co2_light();
    if (board.name == "Fern") return fern();
    fail("no plan for the board " + board.name + ": write one in section 3");
}

// ------------------------------------------------------------------------------------------------
// 4 and 5. One solution for each pin, and their sums

// The page's grid for a net: each cell takes in f x f of ours, with an empty one all round.
struct Grid { int f, gx, gy, cx, cy, nx, ny, layers; };
static int below(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }
static Grid page_grid(const Copper& c, int f, int layers) {
    const int gx = (int)std::lround(c.x0 / c.h), gy = (int)std::lround(c.y0 / c.h);
    const int cx = below(gx, f) - 1, cy = below(gy, f) - 1;
    return {f, gx, gy, cx, cy, below(gx + c.nx - 1, f) - cx + 2, below(gy + c.ny - 1, f) - cy + 2, layers};
}
// Our cells one by one, with the page's cell each lies in: all layers in one, or each in its own.
template <class F> static void each_cell(const Copper& c, const Grid& g, F f) {
    for (int l = 0; l < c.nl; l++) for (int y = 0; y < c.ny; y++) for (int x = 0; x < c.nx; x++) {
        const int to = (g.layers > 1 ? l : 0) * g.nx * g.ny + (below(g.gy + y, g.f) - g.cy) * g.nx + below(g.gx + x, g.f) - g.cx;
        f(l, (l * c.ny + y) * c.nx + x, to, (g.gx + x + 1) % g.f == 0, (g.gy + y + 1) % g.f == 0);
    }
}

// 1 A in at one pin, out at the last: the voltage of each pin, and the current on the page's grid (right, down, from the other side).
struct Unit { vector<double> at, right, down, enters; double crosses, residual; int rounds; };
struct Solved { Net net; Copper copper; Grid grid; vector<Unit> unit; };

static Copper lay(const Board& board, const Plan& plan, const Net& net) {
    vector<string> names;
    for (const Pin& p : net.pins) names.push_back(p.name);
    return lay(board, plan.stack, net.name, names, net.h);
}

static vector<Solved> solve_board(const Board& board, const Plan& plan) {
    vector<Solved> all;
    for (const Net& net : plan.nets) {
        Solved s{net, lay(board, plan, net), {}, {}};
        s.grid = page_grid(s.copper, net.coarse, net.back && plan.sides ? 2 : 1);
        const size_t n = 2 * (size_t)s.grid.nx * s.grid.ny;
        const int N = s.copper.nx * s.copper.ny;
        for (size_t k = 0; k + 1 < net.pins.size(); k++) {
            vector<double> amps(net.pins.size(), 0);
            amps[k] = 1;
            amps.back() = -1;
            const Flow f = push(s.copper, spread(s.copper, amps));
            Unit u{f.at, vector<double>(n, 0), vector<double>(n, 0), vector<double>(n, 0), measured(s.copper, f, (int)k), f.residual, f.rounds};
            each_cell(s.copper, s.grid, [&](int l, int i, int to, bool right, bool down) {
                if (right) u.right[to] += f.fx[i];
                if (down) u.down[to] += f.fy[i];
                if (s.grid.layers == 2) u.enters[to] += l ? f.fz[i - N] : -f.fz[i];
            });
            s.unit.push_back(std::move(u));
        }
        all.push_back(std::move(s));
    }
    return all;
}

static double average(const Plan& plan, const Pin& p, size_t load) { return plan.duty * p.on[load] + (1 - plan.duty) * p.off[load]; }

// Voltage of pin j when the pins carry `amps`: the sum of the solutions.
static double volts(const Solved& s, size_t j, const vector<double>& amps) {
    double v = 0;
    for (size_t k = 0; k < s.unit.size(); k++) v += amps[k] * s.unit[k].at[j];
    return v;
}
static size_t index(const Net& net, const string& pin) {
    for (size_t i = 0; i < net.pins.size(); i++) if (net.pins[i].name == pin) return i;
    fail("no pin " + pin);
}

// Three sums over the settings of the loads.
struct Facts {
    Amps input;          // A drawn from the supply, per A
    vector<Amps> lost;   // V on each of the plan's ways, per A
    vector<Amps> heat;   // W in all copper: the sum of heat[a][b] * load a * load b
};

static Facts facts(const Plan& plan, const vector<Solved>& all) {
    const size_t loads = plan.input.size();
    Facts f{plan.input, vector<Amps>(plan.lost.size(), Amps(loads, 0)), vector<Amps>(loads, Amps(loads, 0))};
    for (const Solved& s : all) {
        const auto& pins = s.net.pins;
        auto currents = [&](size_t load, int phase) {   // 0 off, 1 on, 2 the average
            vector<double> a;
            for (const Pin& p : pins) a.push_back(phase == 2 ? average(plan, p, load) : phase ? p.on[load] : p.off[load]);
            return a;
        };
        for (size_t which = 0; which < plan.lost.size(); which++) for (const Stretch& w : plan.lost[which].way) if (w.net == s.net.name)
            for (size_t load = 0; load < loads; load++) f.lost[which][load] += volts(s, index(s.net, w.from), currents(load, 2)) - volts(s, index(s.net, w.to), currents(load, 2));
        // Heat goes with the square of the current, so the averages are not enough where a switch and a diode take turns.
        for (int phase = 0; phase < 2; phase++)
            for (size_t a = 0; a < loads; a++) for (size_t b = 0; b < loads; b++) {
                const auto ia = currents(a, phase), ib = currents(b, phase);
                for (size_t j = 0; j < pins.size(); j++) f.heat[a][b] += (phase ? plan.duty : 1 - plan.duty) * ia[j] * volts(s, j, ib);
            }
    }
    return f;
}

struct Reading { double input; vector<double> lost; double heat; };
static Reading reading(const Facts& f, const Amps& set) {
    Reading r{0, vector<double>(f.lost.size(), 0), 0};
    for (size_t a = 0; a < set.size(); a++) {
        r.input += f.input[a] * set[a];
        for (size_t w = 0; w < f.lost.size(); w++) r.lost[w] += f.lost[w][a] * set[a];
        for (size_t b = 0; b < set.size(); b++) r.heat += f.heat[a][b] * set[a] * set[b];
    }
    return r;
}

// The same numbers without the sums: every net solved again, for this one setting.
static Reading solved_directly(const Board& board, const Plan& plan, const Amps& set) {
    Reading r{0, vector<double>(plan.lost.size(), 0), 0};
    for (size_t a = 0; a < set.size(); a++) r.input += plan.input[a] * set[a];
    for (const Net& net : plan.nets) {
        Copper c = lay(board, plan, net);
        auto run = [&](auto of) {
            vector<double> amps;
            for (const Pin& p : net.pins) {
                amps.push_back(0);
                for (size_t a = 0; a < set.size(); a++) amps.back() += of(p, a) * set[a];
            }
            const Flow f = push(c, spread(c, amps));
            double heat = 0;
            for (size_t j = 0; j < amps.size(); j++) heat += amps[j] * f.at[j];
            return std::pair{f.at, heat};
        };
        const auto [mean, heat] = run([&](const Pin& p, size_t a) { return average(plan, p, a); });
        for (size_t w = 0; w < plan.lost.size(); w++) for (const Stretch& s : plan.lost[w].way)
            if (s.net == net.name) r.lost[w] += mean[index(net, s.from)] - mean[index(net, s.to)];
        if (plan.duty == 1) { r.heat += heat; continue; }
        r.heat += plan.duty * run([](const Pin& p, size_t a) { return p.on[a]; }).second + (1 - plan.duty) * run([](const Pin& p, size_t a) { return p.off[a]; }).second;
    }
    return r;
}

// ------------------------------------------------------------------------------------------------
// Proof of the solver against formulas

static void check_strip(double degrees, double h) {
    // A strip 30 x 2 mm between two measuring lines, turned by an angle. R = L / (sigma w t).
    const double q = degrees * kPi / 180, half = 20, w = 2;
    const Vec d{std::cos(q), std::sin(q)}, c{25, 25};
    Copper n;
    n.h = h;
    n.nx = n.ny = (int)std::lround(50 / h);
    const int N = n.nx * n.ny;
    Shape s;
    for (auto [a, b] : {std::pair{-half, -1.0}, {half, -1.0}, {half, 1.0}, {-half, 1.0}})
        s.pts.push_back({c.x + a * d.x - b * w / 2 * d.y, c.y + a * d.y + b * w / 2 * d.x});
    n.fill = coverage({s}, {0, 0, 1 / h, n.nx, n.ny}, [](const Shape&) { return true; });
    n.nl = 1;
    n.sheet = {kCopper * kOunce};
    vector<double> in(N, 0);
    auto along = [&](int i) { return ((i % n.nx + 0.5) * h - c.x) * d.x + ((i / n.nx + 0.5) * h - c.y) * d.y; };
    for (int side : {-1, 1}) {
        double total = 0;
        for (int i = 0; i < N; i++) if (n.fill[i] > 0 && side * along(i) > half - 2) total += n.fill[i];
        for (int i = 0; i < N; i++) if (n.fill[i] > 0 && side * along(i) > half - 2) in[i] = -side * n.fill[i] / total;
    }
    ready(n);
    const Flow f = push(n, in);
    double v[2] = {}, m[2] = {};
    for (int i = 0; i < N; i++)
        for (int k = 0; k < 2; k++) {
            const double off = along(i) - (k ? 15 : -15);
            if (n.fill[i] > 0.99 && std::fabs(off) < 0.5) { v[k] += f.v[i]; m[k] += 1; }
        }
    const double got = v[0] / m[0] - v[1] / m[1], want = 30.0 / (w * kCopper * kOunce);
    std::printf("  strip 30 x 2 mm, turned %2.0f degrees: %.4f mOhm, formula %.4f, off by %+.2f %%\n", degrees, got * 1e3, want * 1e3, (got / want - 1) * 100);
}

static void check_ring(double h) {
    // Current from a leg outwards through a round plate. R = ln(r2 / r1) / (2 pi sigma t).
    Copper n;
    n.h = h;
    n.nx = n.ny = (int)std::lround(42 / h);
    const int N = n.nx * n.ny;
    const Vec c{21, 21};
    n.fill = coverage({Shape{{c}, 20, {}, "", ""}}, {0, 0, 1 / h, n.nx, n.ny}, [](const Shape&) { return true; });
    n.nl = 1;
    n.sheet = {kCopper * kOunce};
    vector<double> b(N, 0);
    auto radius = [&](int i) { return length({(i % n.nx + 0.5) * h - c.x, (i / n.nx + 0.5) * h - c.y}); };
    double in = 0, out = 0;
    for (int i = 0; i < N; i++) { if (radius(i) < 0.65) in++; if (radius(i) > 19 && n.fill[i] > 0) out += n.fill[i]; }
    for (int i = 0; i < N; i++) { if (radius(i) < 0.65) b[i] = 1 / in; if (radius(i) > 19 && n.fill[i] > 0) b[i] = -n.fill[i] / out; }
    ready(n);
    const Flow f = push(n, b);
    double v[2] = {}, m[2] = {};
    for (int i = 0; i < N; i++) for (int k = 0; k < 2; k++) if (std::fabs(radius(i) - (k ? 15 : 1)) < h) { v[k] += f.v[i]; m[k]++; }
    const double got = v[0] / m[0] - v[1] / m[1], want = std::log(15.0) / (2 * kPi * kCopper * kOunce);
    std::printf("  round plate, from 1 to 15 mm:        %.4f mOhm, formula %.4f, off by %+.2f %%\n", got * 1e3, want * 1e3, (got / want - 1) * 100);
}

static void print_numbers(const Board& board, const Plan& plan) {
    const double h = 0.05;
    std::printf("The solver against formulas, cells of %.2f mm\n", h);
    for (double q : {0.0, 30.0, 45.0}) check_strip(q, h);
    check_ring(h);
    std::printf("\nCopper %.0f um outside, %.3f mOhm a square\n\n", kOunce * 1e6, 1e3 / (kCopper * kOunce));
    const auto all = solve_board(board, plan);
    for (const Solved& s : all) {
        const auto& pins = s.net.pins;
        const size_t last = pins.size() - 1;
        std::printf("%s: %d x %d cells of %.2f mm on %d layers\n", s.net.name.c_str(), s.copper.nx, s.copper.ny, s.copper.h, s.copper.nl);
        for (size_t k = 0; k < last; k++) {
            const Unit& u = s.unit[k];
            std::printf("   1 A from %s to %s: %.3f mV, %.6f A crosses the border of the pin, %d rounds, residual %.0e\n", pins[k].name.c_str(), pins[last].name.c_str(),
                1e3 * (u.at[k] - u.at[last]), u.crosses, u.rounds, u.residual);
        }
        // Swap the pin where the current enters with the one where the voltage is read: nothing may change.
        double worst = 0;
        for (size_t j = 0; j < last; j++) for (size_t k = 0; k < last; k++)
            worst = std::max(worst, std::fabs((s.unit[k].at[j] - s.unit[k].at[last]) - (s.unit[j].at[k] - s.unit[j].at[last])));
        if (last > 1) std::printf("   swapping the pins changes %.0e mV at most\n", worst * 1e3);
    }
    const Facts f = facts(plan, all);
    for (const Setting& s : plan.settings) {
        const Reading a = reading(f, s.set), b = solved_directly(board, plan, s.set);
        const double unit = plan.unit;
        std::printf("\n%s: %.4g %s drawn\n", s.name.c_str(), a.input, unit == 1 ? "A" : "mA");
        for (size_t w = 0; w < a.lost.size(); w++)
            std::printf("   lost in the copper %s: %.4f mV as a sum, %.4f solved again\n", plan.lost[w].what.c_str(), a.lost[w] * unit * 1e3, b.lost[w] * unit * 1e3);
        std::printf("   heat in the copper: %.4g mW as a sum, %.4g solved again\n", a.heat * unit * unit * 1e3, b.heat * unit * unit * 1e3);
    }
}

// ------------------------------------------------------------------------------------------------
// 6. The fields for the page. Each cell of the page's grid takes in f x f cells of ours; the current through its right
//    face is the sum of theirs. All numbers are whole multiples of one small current, rounded so that nothing gets lost:
//    in every cell, what flows in flows out, exactly. So only the right faces and the places where current enters
//    or changes layers are stored; the page works out the lower faces while it reads.

struct Field { Amps per; vector<int> right, down, enters; };   // per: the picture's amperes at a setting of the loads
struct Fields { double x, y, h; int nx, ny, layers; vector<Field> fields; };

static Fields fields(const Plan& plan, const Solved& s) {
    const Copper& c = s.copper;
    const Grid& g = s.grid;
    const int nx = g.nx, ny = g.ny, n = nx * ny, f = g.f;
    const double unit = s.net.unit;
    Fields out{g.cx * f * c.h, g.cy * f * c.h, f * c.h, nx, ny, g.layers, {}};
    const auto& pins = s.net.pins;
    const size_t loads = plan.input.size();

    // Two pins: one field for all loads. More: one for each load that uses the net.
    vector<Amps> per;
    if (pins.size() == 2) per = {pins[0].on};
    else for (size_t load = 0; load < loads; load++) {
        bool any = false;
        for (const Pin& p : pins) any = any || average(plan, p, load) != 0;
        if (any) { per.push_back(Amps(loads, 0)); per.back()[load] = 1; }
    }
    for (const Amps& mine : per) {
        vector<double> amps;   // of each pin, for 1 A of this field
        for (const Pin& p : pins) amps.push_back(pins.size() == 2 ? (&p == &pins[0] ? 1 : -1) : average(plan, p, std::find(mine.begin(), mine.end(), 1) - mine.begin()));
        const vector<double> b = spread(c, amps);
        vector<double> X(2 * n, 0), Y(2 * n, 0), D(2 * n, 0);
        for (size_t k = 0; k < s.unit.size(); k++) if (amps[k] != 0) for (int i = 0; i < 2 * n; i++) {
            X[i] += amps[k] * s.unit[k].right[i] / unit;
            Y[i] += amps[k] * s.unit[k].down[i] / unit;
            D[i] += amps[k] * s.unit[k].enters[i] / unit;
        }
        each_cell(c, g, [&](int, int i, int to, bool, bool) { D[to] += b[i] / unit; });
        // Whole numbers for what enters each cell, such that every piece of copper still balances: round the running sum.
        vector<int> enters(2 * n, 0), seen(2 * n, 0);
        vector<double> rest(2 * n, 0);
        for (int first = 0; first < 2 * n; first++) {
            if (seen[first]) continue;
            vector<int> piece{first};
            seen[first] = 1;
            for (size_t k = 0; k < piece.size(); k++) {
                const int i = piece[k], x = i % nx, y = i % n / nx;
                auto go = [&](bool open, int o) { if (open && !seen[o]) { seen[o] = 1; piece.push_back(o); } };
                if (x + 1 < nx) go(X[i] != 0, i + 1);
                if (y + 1 < ny) go(Y[i] != 0, i + nx);
                if (x) go(X[i - 1] != 0, i - 1);
                if (y) go(Y[i - nx] != 0, i - nx);
            }
            std::sort(piece.begin(), piece.end());
            double sum = 0, before = 0;
            for (int i : piece) {
                sum += D[i];
                enters[i] = (int)(std::round(sum) - before);
                before = std::round(sum);
                rest[i] = enters[i] - (X[i] - (i % nx ? X[i - 1] : 0) + Y[i] - (i % n >= nx ? Y[i - nx] : 0));
            }
            if (std::fabs(sum) > 0.4) fail("a piece of " + s.net.name + " does not balance");
        }
        // The rounding is a tiny current of its own. Let it flow through the same copper.
        Level L;
        L.nx = nx;
        L.ny = ny;
        L.nl = 2;
        L.gx.assign(2 * n, 0);
        L.gy.assign(2 * n, 0);
        L.gz.assign(n, 0);
        for (int i = 0; i < 2 * n; i++) { L.gx[i] = X[i] != 0; L.gy[i] = Y[i] != 0; }
        auto levels = build_levels(L);
        const Solution fix = solve(levels, rest);
        for (int i = 0; i < 2 * n; i++) {
            if (X[i] != 0) X[i] += fix.v[i] - fix.v[i + 1];
            if (Y[i] != 0) Y[i] += fix.v[i] - fix.v[i + nx];
        }
        // Round the current that passes above a point, instead of each face: then the rounding never adds up.
        Field field{mine, vector<int>(2 * n, 0), vector<int>(2 * n, 0), enters};
        double worst = 0;
        long leaks = 0;
        for (int l = 0; l < out.layers; l++) for (int x = 0; x < nx; x++) {
            double sum = 0, before = 0;
            for (int y = 0; y < ny; y++) {
                const int i = (l * ny + y) * nx + x;
                sum += X[i];
                const double whole = std::floor(sum + 0.5137);
                field.right[i] = (int)(whole - before);
                before = whole;
                field.down[i] = (y ? field.down[i - nx] : 0) + enters[i] - field.right[i] + (x ? field.right[i - 1] : 0);
                worst = std::max({worst, std::fabs(field.down[i] - Y[i]), std::fabs(field.right[i] - X[i])});
                leaks += (X[i] == 0 && field.right[i]) + (Y[i] == 0 && field.down[i]);
            }
        }
        for (double& a : field.per) a *= plan.drawn;
        std::fprintf(stderr, "%-6s %d x %d x %d, unit %.2g mA, rounding at most %.2f units, %ld leaks\n", s.net.name.c_str(), nx, ny, out.layers, unit * 1e3, worst, leaks);
        if (leaks) fail("current leaves the copper");
        out.fields.push_back(std::move(field));
    }
    return out;
}

// ------------------------------------------------------------------------------------------------
// 7. The files

// Points that lie within `off` mm of the line between their neighbours say nothing.
static vector<Vec> plainer(const vector<Vec>& p, double off) {
    if (off <= 0 || p.size() < 4) return p;
    vector<uint8_t> keep(p.size(), 0);
    vector<std::pair<size_t, size_t>> todo{{0, p.size() / 2}, {p.size() / 2, p.size() - 1}};
    keep[0] = keep[p.size() / 2] = keep.back() = 1;
    while (!todo.empty()) {
        const auto [a, b] = todo.back();
        todo.pop_back();
        double worst = off;
        size_t at = 0;
        for (size_t i = a + 1; i < b; i++) {
            const double d = distance_to(Shape{{p[a], p[b]}, 0, {}, "", ""}, p[i]);
            if (d > worst) { worst = d; at = i; }
        }
        if (at) { keep[at] = 1; todo.push_back({a, at}); todo.push_back({at, b}); }
    }
    vector<Vec> out;
    for (size_t i = 0; i < p.size(); i++) if (keep[i]) out.push_back(p[i]);
    return out;
}

static double area(const vector<Vec>& p) {
    double sum = 0;
    for (size_t i = 0; i < p.size(); i++) { const Vec a = p[i], b = p[(i + 1) % p.size()]; sum += a.x * b.y - b.x * a.y; }
    return sum / 2;
}

// The board's own drawing as paths in 1/100 mm from its top left corner: one filled path, and strokes by width.
// `cut`: a region's later contours are holes in its first.
static string paths(const vector<Shape>& shapes, Vec corner, double off = 0, bool cut = false) {
    auto whole = [&](Vec p) { return std::pair{(long)std::lround((p.x - corner.x) * 100), (long)std::lround((p.y - corner.y) * 100)}; };
    auto number = [](string& to, long v) { if (v >= 0 && !to.empty() && std::isdigit((unsigned char)to.back())) to += ' '; to += std::to_string(v); };
    auto trail = [&](string& to, const vector<Vec>& pts, bool closed) {
        auto at = whole(pts[0]);
        to += 'M';
        number(to, at.first);
        number(to, at.second);
        bool first = true;
        for (size_t i = 1; i < pts.size(); i++) {
            const auto next = whole(pts[i]);
            if (next == at) continue;
            if (first) to += 'l';
            first = false;
            number(to, next.first - at.first);
            number(to, next.second - at.second);
            at = next;
        }
        if (closed) to += 'z';
    };
    // All contours turn the same way, so that overlapping ones join.
    auto turned = [&](vector<Vec> p, bool hole = false) {
        if ((area(p) < 0) != hole) std::reverse(p.begin(), p.end());
        return plainer(p, off);
    };
    string fill;
    std::map<long, string> strokes;
    std::map<long, vector<Vec>> open;   // a line that may go on
    auto done = [&](long w) { if (!open[w].empty()) trail(strokes[w], open[w], false); open[w].clear(); };
    for (const Shape& s : shapes) {
        const long w = std::lround(200 * s.r);
        if (!s.region.empty()) for (const auto& c : s.region) trail(fill, turned(c, cut && &c != &s.region[0]), true);
        else if (s.pts.size() == 1 || (s.pts.size() == 2 && length(s.pts[1] - s.pts[0]) < 0.005)) {
            const auto p = whole(s.pts[0]);
            const long r = w / 2;
            fill += 'M';
            number(fill, p.first - r);
            number(fill, p.second);
            for (long d : {2 * r, -2 * r}) fill += "a" + std::to_string(r) + " " + std::to_string(r) + " 0 1 1 " + std::to_string(d) + " 0";
            fill += 'z';
        } else if (s.pts.size() == 2) {
            auto& line = open[w];
            if (!line.empty() && length(line.back() - s.pts[0]) > 1e-6) done(w);
            if (line.empty()) line.push_back(s.pts[0]);
            line.push_back(s.pts[1]);
        } else {
            trail(fill, turned(s.pts), true);
            if (w) trail(strokes[w], turned(s.pts), true);
        }
    }
    for (auto& [w, line] : open) done(w);
    string out = "[[0,\"" + fill + "\"]";
    for (const auto& [w, d] : strokes) if (!d.empty()) out += ",[" + std::to_string(w) + ",\"" + d + "\"]";
    return out + "]";
}

static string text(const char* format, double v) { char t[40]; std::snprintf(t, sizeof t, format, v); return t; }
static string list(const vector<double>& v, const char* format = "%.9g") {
    string s = "[";
    for (double x : v) s += (s.size() > 1 ? "," : "") + text(format, x);
    return s + "]";
}

static void save(const string& path, const string& bytes) {
    std::ofstream f(path, std::ios::binary);
    f.write(bytes.data(), (std::streamsize)bytes.size());
    if (!f) fail("cannot write " + path);
}

static void pack(const Board& board, const Plan& plan, const string& folder) {
    std::filesystem::create_directories(folder);
    const auto all = solve_board(board, plan);
    const Facts f = facts(plan, all);
    const vector<Vec>& edge = board.outline[0].region[0];
    Vec corner{1e9, 1e9}, end{-1e9, -1e9};
    for (Vec p : edge) { corner = {std::min(corner.x, p.x), std::min(corner.y, p.y)}; end = {std::max(end.x, p.x), std::max(end.y, p.y)}; }

    auto comma = [](const auto& items, auto write) { string all; for (const auto& item : items) all += (all.empty() ? "" : ",") + write(item); return all; };
    if (plan.lamps.empty())   // what a dial shows comes from its firmware (lights.c)
        save(folder + "/facts.json",
            "{\n  \"most\": " + list(plan.most) + ",\n  \"input\": " + list(f.input) + ",\n  \"lost\": " + list(f.lost[0]) +
            ",\n  \"heat\": [" + list(f.heat[0]) + ", " + list(f.heat[1]) + "]\n}\n");

    std::map<string, bool> supply, back;
    for (const Net& n : plan.nets) (n.back ? back : supply)[n.name] = true;
    const vector<Shape>&top = board.copper.front(), &bottom = board.copper.back();
    const double off = plan.sides ? 0 : 0.012;
    auto pick = [&](const vector<Shape>& from, auto keep) { vector<Shape> v; for (const Shape& s : from) if (keep(s)) v.push_back(s); return paths(v, corner, off); };
    auto is_supply = [&](const Shape& s) { return supply.count(s.net) > 0; };
    auto is_back = [&](const Shape& s) { return back.count(s.net) > 0; };
    auto is_other = [&](const Shape& s) { return !supply.count(s.net) && !back.count(s.net); };
    // Where all layers are added up, the supply's copper on all of them is drawn, and nothing of the underside.
    vector<Shape> through = top, under = bottom;
    if (!plan.sides) {
        for (size_t l = 1; l < board.copper.size(); l++) through.insert(through.end(), board.copper[l].begin(), board.copper[l].end());
        under.clear();
    }
    vector<Shape> drilled;
    for (const Hole& o : board.holes) drilled.push_back({{o.c}, o.r, {}, "", ""});
    auto left_out = [&](const Shape& q) {
        for (Vec m : plan.left_out) {
            bool in = true;
            for (Vec p : q.region.empty() ? q.pts : q.region[0]) in = in && std::fabs(p.x - m.x) < 0.4 && std::fabs(p.y - m.y) < 0.5;
            if (in) return true;
        }
        return false;
    };
    // Large white areas are drawn more quietly: a capacitor's dark half, which is printed as hundreds of close strokes, or a dial.
    vector<Shape> print, hatch;
    for (const Shape& a : board.silk) {
        if (left_out(a)) continue;
        int close = 0;
        if (a.pts.size() == 2 && std::fabs(a.pts[0].x - a.pts[1].x) < 1e-6)
            for (const Shape& b : board.silk)
                close += b.pts.size() == 2 && std::fabs(b.pts[0].x - b.pts[1].x) < 1e-6 && std::fabs(a.pts[0].x - b.pts[0].x) < 0.5 && std::fabs(a.pts[0].y - b.pts[0].y) < 8;
        (close > 12 || (!a.region.empty() && std::fabs(area(a.region[0])) > 30) ? hatch : print).push_back(a);
    }

    string head = "{\"size\":" + list({end.x - corner.x, end.y - corner.y}, "%g") + ",\"most\":" + list(plan.most);
    head += ",\"art\":{\"outline\":" + paths(board.outline, corner, off, true) + ",\"supply\":" + pick(through, is_supply) + ",\"back\":" + pick(top, is_back) + ",\"other\":" + pick(top, is_other);
    head += ",\"under\":" + pick(under, is_back) + ",\"underOther\":" + pick(under, [&](const Shape& s) { return !is_back(s); });
    head += ",\"pads\":" + pick(top, [](const Shape& s) { return !s.pad.empty(); });
    head += ",\"holes\":" + paths(drilled, corner) + ",\"print\":" + paths(print, corner, off) + ",\"hatch\":" + paths(hatch, corner, off) + "},\"ways\":[";
    head += comma(plan.ways, [&](const Way& w) {
        string t = "{\"amps\":" + list(w.amps, "%.6g") + ",\"back\":" + (w.back ? "true" : "false") + ",\"spread\":" + text("%g", w.spread) + ",\"soak\":" + text("%g", w.soak) + ",\"light\":" + text("%g", w.light) + ",\"open\":" + std::to_string(w.open) + ",\"route\":[";
        for (size_t i = 0; i < w.route.size(); i++) t += (i ? "," : "") + text("%.4g", w.route[i].x - corner.x) + "," + text("%.4g", w.route[i].y - corner.y);
        return t + "]}";
    });
    head += "],\"labels\":[";
    head += comma(plan.labels, [&](const Label& l) { return "[\"" + l.text + "\"," + text("%g", l.at.x - corner.x) + "," + text("%g", l.at.y - corner.y) + "," + std::to_string(l.side) + "]"; });
    if (!plan.lamps.empty()) {   // the middle of each lamp's pads
        head += "],\"lamps\":{\"dark\":" + text("%g", plan.dark) + ",\"at\":[" + comma(plan.lamps, [&](const string& name) {
            Vec sum;
            int pads = 0;
            for (const Shape& s : top) if (s.pad.rfind(name + ".", 0) == 0) {
                Vec mean;
                for (Vec p : s.pts) mean = {mean.x + p.x / s.pts.size(), mean.y + p.y / s.pts.size()};
                sum = {sum.x + mean.x, sum.y + mean.y};
                pads++;
            }
            if (!pads) fail("no lamp " + name);
            return "[" + text("%.4g", sum.x / pads - corner.x) + "," + text("%.4g", sum.y / pads - corner.y) + "]";
        }) + "]},\"grids\":[";
    } else head += "],\"grids\":[";
    string planes;
    bool first = true;
    for (const Solved& s : all) {
        const Fields g = fields(plan, s);
        head += first ? "{" : ",{";
        first = false;
        head += "\"back\":" + string(s.net.back ? "true" : "false") + ",\"x\":" + text("%.4g", g.x - corner.x) + ",\"y\":" + text("%.4g", g.y - corner.y) + ",\"h\":" + text("%g", g.h) + ",\"nx\":" + std::to_string(g.nx) + ",\"ny\":" + std::to_string(g.ny) + ",\"layers\":" + std::to_string(g.layers) + ",\"unit\":" + text("%g", s.net.unit);
        // The roundings of many fields hardly add up: what is only rounding is less than the page assumes for one or two.
        if (g.fields.size() > 2) head += ",\"faint\":" + text("%.2g", 4 / std::sqrt(g.fields.size()));
        head += ",\"per\":[";
        head += comma(g.fields, [&](const Field& field) { return list(field.per); }) + "]}";
        const size_t n = (size_t)g.nx * g.ny * g.layers;
        for (const Field& field : g.fields) {
            // Small numbers pack best: store how far each one is from what its neighbours suggest, low bytes first.
            string low(n, 0), high(n, 0);
            auto store = [&](auto value) {
                for (size_t i = 0; i < n; i++) {
                    const int v = value(i), z = v >= 0 ? 2 * v : -2 * v - 1;
                    if (z > 65535) fail("a current is too large to store");
                    low[i] = (char)(z & 255);
                    high[i] = (char)(z >> 8);
                }
                planes += low + high;
            };
            const int per_layer = g.nx * g.ny;
            store([&](size_t i) {
                const int x = (int)(i % g.nx), y = (int)(i % per_layer) / g.nx;
                const int left = x ? field.right[i - 1] : 0, up = y ? field.right[i - g.nx] : 0;
                return field.right[i] - (left + up) / 2;
            });
            store([&](size_t i) { return field.enters[i]; });
        }
    }
    head += "]}";
    while (head.size() % 4) head += ' ';
    string bytes;
    for (int k = 0; k < 4; k++) bytes += (char)(head.size() >> (8 * k) & 255);
    save(folder + "/flow.bin", bytes + head + planes);
    std::fprintf(stderr, "flow.bin: %zu bytes of drawing, %zu of fields\n", head.size(), planes.size());
}

int main(int argc, char** argv) {
    const string what = argc > 2 ? argv[1] : "";
    if (what != "numbers" && what != "settings" && !(what == "pack" && argc > 3)) fail("use: current numbers|settings <gerber folder>, or current pack <gerber folder> <out folder>");
    const double start = now();
    const Board board = read_board(argv[2]);
    const Plan plan = ::plan(board);
    if (what == "numbers") print_numbers(board, plan);
    if (what == "settings") {
        const double unit = plan.unit;
        string all;
        for (const Setting& s : plan.settings) {
            const Reading r = solved_directly(board, plan, s.set);
            string set, lost;
            for (double a : s.set) set += (set.empty() ? "" : ", ") + text("%g", a);
            for (double v : r.lost) lost += (lost.empty() ? "" : ", ") + text("%.6g", v * unit);
            if (r.lost.size() > 1) lost = "[" + lost + "]";
            all += string(all.empty() ? "" : ",\n") + "  { \"set\": [" + set + "], \"input\": " + text("%.6g", r.input) + ", \"lost\": " + lost + ", \"heat\": " + text("%.6g", r.heat * unit * unit) + " }";
        }
        std::printf("[\n%s\n]\n", all.c_str());
    }
    if (what == "pack") pack(board, plan, argv[3]);
    std::fprintf(stderr, "%.1f s\n", now() - start);
}
