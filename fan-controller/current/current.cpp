// current.cpp: how the current spreads through the copper of a real circuit board, for any setting of its loads.
//
//   current numbers  <gerber folder>              the checks of the solver, and the results
//   current settings <gerber folder>              five settings solved directly, as JSON: what the page's sums are tested against
//   current pack     <gerber folder> <out folder> flow.bin (the fields and the drawing) and facts.json (the read-outs)
//
// 1  read the factory files (Gerber copper with net and pad names, silkscreen, outline, drill)
// 2  lay each net on a grid of 0.05 mm, two layers joined by plated holes and soldered legs
// 3  solve div(sigma t grad V) = 0 per net: conjugate gradients with a multigrid preconditioner
// 4  once for every pin that carries current: 1 A in there, 1 A out at the net's reference pin
// 5  copper is linear, so any setting of the loads is a weighted sum of those solutions
//
// Plain C++20, no libraries. Units: mm, A, V, S unless a name says otherwise.

#include <algorithm>
#include <array>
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
    vector<Shape> top, bottom, silk, outline;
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
            out.push_back({{std::atof(line.c_str() + 1), -std::atof(line.c_str() + y + 1)}, d / 2, plated, d < 0.5});
        }
    }
}

static Board read_board(const string& dir) {
    Board b;
    auto file = [&](const string& end) {   // KiCad's names: "<board>-F_Cu.gtl"
        for (const auto& f : std::filesystem::directory_iterator(dir)) if (f.path().string().ends_with(end)) return f.path().string();
        fail("no file " + end + " in " + dir);
    };
    b.top = read_gerber(file("-F_Cu.gtl"));
    b.bottom = read_gerber(file("-B_Cu.gbl"));
    b.silk = read_gerber(file("-F_Silkscreen.gto"));
    b.outline = read_gerber(file("-Edge_Cuts.gm1"));
    read_drill(file("-PTH.drl"), true, b.holes);
    read_drill(file("-NPTH.drl"), false, b.holes);

    // The outline arrives as loose lines: chain them into one contour.
    vector<Shape> lines = b.outline;
    vector<Vec> loop = lines[0].pts;
    lines.erase(lines.begin());
    while (!lines.empty()) {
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
    Shape s;
    s.region = {loop};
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
    int nx = 0, ny = 0;               // two layers, index (layer * ny + y) * nx + x
    vector<float> gx, gy, gz, inv;    // to the right, down, to the other layer; 1 / sum
    vector<float> x, b, r;
};

static void finish(Level& L) {
    const int nx = L.nx, ny = L.ny, n = nx * ny;
    L.inv.assign(2 * n, 0);
    for (int i = 0; i < 2 * n; i++) {
        const int c = i % n, x = c % nx, y = c / nx;
        float d = L.gx[i] + L.gy[i] + L.gz[c];
        if (x) d += L.gx[i - 1];
        if (y) d += L.gy[i - nx];
        L.inv[i] = d > 0 ? 1 / d : 0;
    }
    L.x.assign(2 * n, 0);
    L.b.assign(2 * n, 0);
    L.r.assign(2 * n, 0);
}

// Sum of g * neighbour for one cell. Edges of the grid carry g = 0, and reads stay inside.
template <class T> static inline T pull(const Level& L, const T* v, int i, int c, int other) {
    const int nx = L.nx;
    T s = L.gx[i] * v[i + (L.gx[i] > 0)] + L.gy[i] * v[i + (L.gy[i] > 0 ? nx : 0)] + L.gz[c] * v[other];
    if (c % nx) s += L.gx[i - 1] * v[i - 1];
    if (c >= nx) s += L.gy[i - nx] * v[i - nx];
    return s;
}

static void smooth(Level& L, int colour) {
    const int nx = L.nx, ny = L.ny, n = nx * ny;
    parallel_rows(ny, 2 * nx, [&](int y0, int y1) {
        for (int l = 0; l < 2; l++)
            for (int y = y0; y < y1; y++)
                for (int x = (y + l + colour) & 1; x < nx; x += 2) {
                    const int c = y * nx + x, i = l * n + c;
                    if (L.inv[i] > 0) L.x[i] = (L.b[i] + pull(L, L.x.data(), i, c, i + (l ? -n : n))) * L.inv[i];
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
        const int fn = f.nx * f.ny, cn = c.nx * c.ny;
        c.gx.assign(2 * cn, 0);
        c.gy.assign(2 * cn, 0);
        c.gz.assign(cn, 0);
        for (int l = 0; l < 2; l++)
            for (int y = 0; y < f.ny; y++)
                for (int x = 0; x < f.nx; x++) {
                    const int i = l * fn + y * f.nx + x, k = l * cn + (y / 2) * c.nx + x / 2;
                    if (x & 1) c.gx[k] += 0.5f * f.gx[i];  // two in parallel, each twice as long
                    if (y & 1) c.gy[k] += 0.5f * f.gy[i];
                    if (!l) c.gz[k] += f.gz[i];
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
    parallel_rows(C.ny, 8 * C.nx, [&](int y0, int y1) {
        for (int l = 0; l < 2; l++)
            for (int cy = y0; cy < y1; cy++) {
                float* row = &C.b[l * cn + cy * C.nx];
                std::fill(row, row + C.nx, 0.0f);
                for (int y = 2 * cy; y < std::min(ny, 2 * cy + 2); y++)
                    for (int x = 0; x < nx; x++) {
                        const int c = y * nx + x, i = l * n + c;
                        if (L.inv[i] > 0) row[x >> 1] += L.b[i] - L.x[i] / L.inv[i] + pull(L, L.x.data(), i, c, i + (l ? -n : n));
                    }
            }
    });
    vcycle(all, k + 1);
    parallel_rows(ny, 2 * nx, [&](int y0, int y1) {
        for (int l = 0; l < 2; l++)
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
    const size_t N = 2 * (size_t)n;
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
        parallel_rows(ny, 2 * nx, [&](int y0, int y1) {
            for (int l = 0; l < 2; l++)
                for (int i = l * n + y0 * nx; i < l * n + y1 * nx; i++) p[i] = z[i] + beta * p[i];
        });
        parallel_rows(ny, 2 * nx, [&](int y0, int y1) {  // q = A p
            for (int l = 0; l < 2; l++)
                for (int y = y0; y < y1; y++)
                    for (int x1 = 0; x1 < nx; x1++) {
                        const int c = y * nx + x1, i = l * n + c;
                        if (!(L.inv[i] > 0)) { q[i] = 0; continue; }
                        const int o = i + (l ? -n : n);
                        double s = L.gx[i] * (p[i] - p[i + (L.gx[i] > 0)]) + L.gy[i] * (p[i] - p[i + (L.gy[i] > 0 ? nx : 0)]) + L.gz[c] * (p[i] - p[o]);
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
constexpr double kThick = 35e-6;          // m, 1 oz, from the job file
constexpr double kBoardThick = 1.6e-3;    // m
constexpr double kPlating = 18e-6;        // m, on the wall of a via
constexpr double kPin = 1.5e7;            // S/m, solder and brass leg in a component hole
constexpr double kSheet = kCopper * kThick;  // S per square

struct Copper {
    string net;
    double h = 0, x0 = 0, y0 = 0;   // cell size and corner, mm
    int nx = 0, ny = 0;
    vector<float> fill;             // share of the cell that is copper (6.2 where a leg fills the hole)
    vector<float> gz;               // conductance to the other layer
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
    const int N = c.nx * c.ny;
    L.gx.assign(2 * N, 0);
    L.gy.assign(2 * N, 0);
    L.gz = c.gz;
    auto join = [](float a, float b) { return a > 0 && b > 0 ? (float)(kSheet * 2 * a * b / (a + b)) : 0.0f; };
    for (int i = 0; i < 2 * N; i++) {
        const int x = i % N % c.nx, y = i % N / c.nx;
        if (x + 1 < c.nx) L.gx[i] = join(c.fill[i], c.fill[i + 1]);
        if (y + 1 < c.ny) L.gy[i] = join(c.fill[i], c.fill[i + c.nx]);
    }
    c.levels = build_levels(L);
}

// What flows when `b` amps are put into each cell.
static Flow push(Copper& c, const vector<double>& b) {
    Solution s = solve(c.levels, b);
    const Level& L = c.levels[0];
    const int N = c.nx * c.ny;
    Flow f;
    f.v = std::move(s.v);
    f.rounds = s.rounds;
    f.residual = s.residual;
    f.fx.assign(2 * N, 0);
    f.fy.assign(2 * N, 0);
    f.fz.assign(N, 0);
    for (int i = 0; i < 2 * N; i++) {
        if (L.gx[i] > 0) f.fx[i] = (float)(L.gx[i] * (f.v[i] - f.v[i + 1]));
        if (L.gy[i] > 0) f.fy[i] = (float)(L.gy[i] * (f.v[i] - f.v[i + c.nx]));
        if (i < N && c.gz[i] > 0) f.fz[i] = (float)(c.gz[i] * (f.v[i] - f.v[i + N]));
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
    vector<double> b(2 * (size_t)c.nx * c.ny, 0);
    for (size_t k = 0; k < amps.size(); k++) for (int i : c.cells[k]) b[i] += amps[k] / c.cells[k].size();
    return b;
}

static Copper lay(const Board& board, const string& net, const vector<string>& pins, double h) {
    Copper n;
    n.net = net;
    n.h = h;
    // The part of the board this net covers, plus a cell all round.
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    auto grow = [&](Vec p, double r) {
        x0 = std::min(x0, p.x - r); y0 = std::min(y0, p.y - r);
        x1 = std::max(x1, p.x + r); y1 = std::max(y1, p.y + r);
    };
    auto mine = [&](const Shape& s) { return s.net == net; };
    for (auto* layer : {&board.top, &board.bottom})
        for (const Shape& s : *layer) if (mine(s)) {
            for (Vec p : s.pts) grow(p, s.r);
            for (const auto& c : s.region) for (Vec p : c) grow(p, 0);
        }
    n.x0 = (std::floor(x0 / h) - 1) * h;
    n.y0 = (std::floor(y0 / h) - 1) * h;
    n.nx = (int)std::ceil((x1 - n.x0) / h) + 1;
    n.ny = (int)std::ceil((y1 - n.y0) / h) + 1;
    const int N = n.nx * n.ny;
    const View view{n.x0, n.y0, 1 / h, n.nx, n.ny};
    n.fill = coverage(board.top, view, mine);
    const vector<float> under = coverage(board.bottom, view, mine);
    n.fill.insert(n.fill.end(), under.begin(), under.end());
    n.leg.assign(N, 0);
    n.gz.assign(N, 0);

    auto near = [&](Vec c, double r, auto f) {
        for (int y = std::max(0, (int)((c.y - r - n.y0) / h) - 1); y <= std::min(n.ny - 1, (int)((c.y + r - n.y0) / h) + 1); y++)
            for (int x = std::max(0, (int)((c.x - r - n.x0) / h) - 1); x <= std::min(n.nx - 1, (int)((c.x + r - n.x0) / h) + 1); x++)
                f(y * n.nx + x, length({n.x0 + (x + 0.5) * h - c.x, n.y0 + (y + 0.5) * h - c.y}));
    };
    // Does a pad of this net sit on the hole? Then the hole belongs to it.
    auto owns = [&](const Hole& o) {
        for (const Shape& s : board.top)  // two points without a pad name: a track
            if (mine(s) && s.region.empty() && (s.pts.size() != 2 || !s.pad.empty()) && distance_to(s, o.c) < 0) return true;
        return false;
    };
    for (const Hole& o : board.holes) {
        if (!o.plated || !owns(o)) continue;
        if (o.via) {  // empty, with a plated wall that joins the layers
            vector<int> wall;
            near(o.c, o.r + 2 * h, [&](int c, double d) {
                const float left = (float)std::clamp((d - o.r) / h + 0.5, 0.0, 1.0);
                for (int l = 0; l < 2; l++) n.fill[l * N + c] *= left;
                if (d >= o.r && d < o.r + 1.5 * h && n.fill[c] > 0 && n.fill[N + c] > 0) wall.push_back(c);
            });
            const double g = kCopper * kPi * 2 * o.r * 1e-3 * kPlating / kBoardThick;
            for (int c : wall) n.gz[c] += (float)(g / wall.size());
        } else {      // filled by the leg and solder: half the board's thickness on each layer
            near(o.c, o.r, [&](int c, double d) {
                if (d > o.r) return;
                n.leg[c] = 1;
                for (int l = 0; l < 2; l++) n.fill[l * N + c] = (float)(kPin * kBoardThick / 2 / kSheet);
                n.gz[c] = (float)(kPin * h * h * 1e-6 / kBoardThick);
            });
        }
    }
    for (const string& pin : pins) {
        vector<int> cells;
        for (const Shape& s : board.top) {
            if (s.pad != pin || !mine(s)) continue;
            const Hole* hole = nullptr;
            for (const Hole& o : board.holes) if (o.plated && !o.via && distance_to(s, o.c) < 0) hole = &o;
            if (hole) near(hole->c, hole->r, [&](int c, double d) { if (d <= hole->r) cells.push_back(c); });
            else for (int y = 0; y < n.ny; y++) for (int x = 0; x < n.nx; x++)
                if (distance_to(s, {n.x0 + (x + 0.5) * h, n.y0 + (y + 0.5) * h}) < 0) cells.push_back(y * n.nx + x);
        }
        if (cells.empty()) fail("no pad " + pin);
        n.cells.push_back(cells);
    }
    ready(n);
    return n;
}

// Current that crosses the border of a pin, summed from the solved field.
static double measured(const Copper& n, const Flow& f, int pin) {
    const int N = n.nx * n.ny;
    vector<uint8_t> in(N, 0);
    for (int c : n.cells[pin]) in[c] = 1;
    double s = 0;
    for (int l = 0; l < 2; l++)
        for (int c = 0; c < N; c++) {
            const int i = l * N + c;
            if (f.fx[i] != 0 && in[c] != in[c + 1]) s += in[c] ? f.fx[i] : -f.fx[i];
            if (f.fy[i] != 0 && in[c] != in[c + n.nx]) s += in[c] ? f.fy[i] : -f.fy[i];
        }
    for (int c : n.cells[pin]) if (n.leg[c] == 0) s += f.fz[c];
    return s;
}

// ------------------------------------------------------------------------------------------------
// 3. The board: which pin carries what. Another two-layer board needs another section 3 and nothing else.

// Two loads can be set: the fan, and the 5 V output. The regulator is taken at 24 V in, with the duty from the
// design notes: D = (5 + 0.85) / (BUS - 1.4 + 0.85), BUS = 24 - 0.85. Its switch U1 carries the coil's current for the
// share D of the time, the diode D2 for the rest. So the board draws the fan's current plus D times the 5 V current.
using Amps = std::array<double, 2>;   // per ampere of the fan, per ampere at 5 V
constexpr double kDuty = (5 + 0.85) / (24 - 0.85 - 1.4 + 0.85);
constexpr Amps kMost{3.0, 3.0};       // A, the ends of the page's sliders

struct Pin { string name; Amps on, off; };   // while U1 conducts, while D2 does. Plus: into the copper
struct Wiring { string net; bool back; vector<Pin> pins; };   // back: the return. The last pin is the reference

static vector<Wiring> wiring() {
    const Amps none{0, 0}, fan{1, 0}, out{0, 1}, in{1, kDuty}, from_fan{-1, 0}, from_out{0, -1}, from_in{-1, -kDuty};
    // Between the pulses C1 and C2 fill up; during them they help out, half each.
    const Amps give{0, (1 - kDuty) / 2}, take{0, -kDuty / 2}, give_back{0, -give[1]}, take_back{0, -take[1]};
    return {
        {"/RAW", false, {{"J1.1", in, in}, {"F1.1", from_in, from_in}}},
        {"/FUSED", false, {{"F1.2", in, in}, {"D1.2", from_in, from_in}}},
        {"/BUS", false, {{"C1.1", give, take}, {"C2.1", give, take}, {"J3.1", from_fan, from_fan}, {"U1.1", from_out, none}, {"D1.1", in, in}}},
        {"/FAN-", false, {{"J3.2", fan, fan}, {"Q1.2", from_fan, from_fan}}},
        {"/SW", false, {{"U1.2", out, none}, {"D2.1", none, out}, {"L1.1", from_out, from_out}}},
        {"/5V", false, {{"L1.2", out, out}, {"J2.1", from_out, from_out}}},
        {"/GND", true, {{"Q1.3", fan, fan}, {"J2.2", out, out}, {"C1.2", give_back, take_back}, {"C2.2", give_back, take_back}, {"D2.2", none, from_out}, {"J1.2", from_in, from_in}}},
    };
}

// The way to the fan and back, for the voltage lost on it.
struct Stretch { string net, from, to; };
static const vector<Stretch> kFanWay{{"/RAW", "J1.1", "F1.1"}, {"/FUSED", "F1.2", "D1.2"}, {"/BUS", "D1.1", "J3.1"}, {"/FAN-", "J3.2", "Q1.2"}, {"/GND", "Q1.3", "J1.2"}};

// Drawn, not solved: the wires at the terminals, and the way through the parts, so that the eye can follow it.
struct Way {
    vector<Vec> route;    // in the direction of the current, in the Gerbers' coordinates
    Amps amps;
    bool back;
    double spread, soak, light;   // mm to each side; mm over which strands join and leave; brightness
    int open;                     // which end hangs in the air: -1 the first, 1 the last, 0 none
};
static vector<Way> ways() {
    auto bow = [](Vec a, double drop, Vec b, double depth) {   // from a, half a turn, to b
        vector<Vec> p{a};
        for (int i = 0; i <= 24; i++) {
            const double q = kPi * i / 24;
            p.push_back({(a.x + b.x) / 2 + (a.x - b.x) / 2 * std::cos(q), a.y + drop + depth * std::sin(q)});
        }
        p.push_back(b);
        return p;
    };
    vector<Vec> coil{{122.0, 91}, {125.4, 91}};   // L1: four turns, as in the drawing symbol
    for (int i = 0; i <= 160; i++) {
        const double q = i / 160.0, a = 2 * kPi * 4 * q, big = 2.1;
        coil.push_back({126.0 + 10.0 * q + big * std::sin(a), 91 - big * (1 - std::cos(a))});
    }
    coil.push_back({136.6, 91});
    coil.push_back({140.0, 91});
    const Amps in{1, kDuty}, fan{1, 0}, out{0, 1}, on{0, kDuty}, off{0, 1 - kDuty};
    const double reach = 21.5, wide = 0.72;
    auto wire = [&](Vec pin, double side, bool leaves) {
        const Vec far{pin.x + side * reach, pin.y};
        return leaves ? vector<Vec>{pin, far} : vector<Vec>{far, pin};
    };
    return {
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
}

// What the wires are, written between them. side: 1 ends at the point, -1 starts there.
struct Label { string text; Vec at; int side; };
static const vector<Label> kLabels{{"24 V in", {78.4, 74.5}, 1}, {"Fan", {78.4, 96.5}, 1}, {"5 V out", {157.6, 73.5}, -1}};

// The triangles that mark pin 1 of J1, J2 and J3 lie on glowing copper and would read as arrows, two of them
// against the current: they are left out of the drawing.
static const vector<Vec> kLeftOut{{80.6, 72}, {80.6, 94}, {155.25, 76}};

// ------------------------------------------------------------------------------------------------
// 4 and 5. One solution for each pin, and their sums

struct Solved { Wiring wiring; Copper copper; vector<Flow> unit; };   // unit[k]: 1 A in at pin k, out at the last

static Copper lay(const Board& board, const Wiring& w, double h) {
    vector<string> names;
    for (const Pin& p : w.pins) names.push_back(p.name);
    return lay(board, w.net, names, h);
}

static vector<Solved> solve_board(const Board& board, double h) {
    vector<Solved> all;
    for (const Wiring& w : wiring()) {
        Solved s{w, lay(board, w, h), {}};
        for (size_t k = 0; k + 1 < w.pins.size(); k++) {
            vector<double> amps(w.pins.size(), 0);
            amps[k] = 1;
            amps.back() = -1;
            s.unit.push_back(push(s.copper, spread(s.copper, amps)));
            vector<double>().swap(s.unit.back().v);   // the voltages at the pins are kept
        }
        all.push_back(std::move(s));
    }
    return all;
}

static double average(const Pin& p, int load) { return kDuty * p.on[load] + (1 - kDuty) * p.off[load]; }

// Voltage of pin j when the pins carry `amps`: the sum of the solutions.
static double volts(const Solved& s, size_t j, const vector<double>& amps) {
    double v = 0;
    for (size_t k = 0; k < s.unit.size(); k++) v += amps[k] * s.unit[k].at[j];
    return v;
}

// All the page needs: three sums over the settings of the two loads.
struct Facts {
    Amps input{1, kDuty};       // A drawn from the supply, per A
    Amps lost{0, 0};            // V on the way to the fan and back, per A
    double heat[2][2] = {};     // W in all copper: the sum of heat[a][b] * load a * load b
};

static Facts facts(const vector<Solved>& all) {
    Facts f;
    for (const Solved& s : all) {
        const auto& pins = s.wiring.pins;
        auto index = [&](const string& name) { for (size_t i = 0; i < pins.size(); i++) if (pins[i].name == name) return i; fail("no pin " + name); };
        auto currents = [&](int load, int phase) {   // 0 off, 1 on, 2 the average
            vector<double> a;
            for (const Pin& p : pins) a.push_back(phase == 2 ? average(p, load) : phase ? p.on[load] : p.off[load]);
            return a;
        };
        for (const Stretch& w : kFanWay) if (w.net == s.wiring.net)
            for (int load = 0; load < 2; load++) f.lost[load] += volts(s, index(w.from), currents(load, 2)) - volts(s, index(w.to), currents(load, 2));
        // Heat goes with the square of the current, so the averages are not enough: U1 and D2 take turns.
        for (int phase = 0; phase < 2; phase++)
            for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) {
                const auto ia = currents(a, phase), ib = currents(b, phase);
                for (size_t j = 0; j < pins.size(); j++) f.heat[a][b] += (phase ? kDuty : 1 - kDuty) * ia[j] * volts(s, j, ib);
            }
    }
    return f;
}

struct Reading { double input, lost, heat; };
static Reading reading(const Facts& f, Amps set) {
    Reading r{0, 0, 0};
    for (int a = 0; a < 2; a++) {
        r.input += f.input[a] * set[a];
        r.lost += f.lost[a] * set[a];
        for (int b = 0; b < 2; b++) r.heat += f.heat[a][b] * set[a] * set[b];
    }
    return r;
}

// The same three numbers without the sums: every net solved again, for this one setting.
static Reading solved_directly(const Board& board, Amps set, double h) {
    Reading r{set[0] + kDuty * set[1], 0, 0};
    for (const Wiring& w : wiring()) {
        Copper c = lay(board, w, h);
        auto run = [&](auto of) {
            vector<double> amps;
            for (const Pin& p : w.pins) amps.push_back(of(p, 0) * set[0] + of(p, 1) * set[1]);
            const Flow f = push(c, spread(c, amps));
            double heat = 0;
            for (size_t j = 0; j < amps.size(); j++) heat += amps[j] * f.at[j];
            return std::pair{f, heat};
        };
        auto pin = [&](const string& name) { size_t i = 0; while (w.pins[i].name != name) i++; return i; };
        const Flow mean = run(average).first;
        for (const Stretch& s : kFanWay) if (s.net == w.net) r.lost += mean.at[pin(s.from)] - mean.at[pin(s.to)];
        r.heat += kDuty * run([](const Pin& p, int l) { return p.on[l]; }).second + (1 - kDuty) * run([](const Pin& p, int l) { return p.off[l]; }).second;
    }
    return r;
}

static const vector<Amps> kSettings{{1.5, 2}, {0, 2}, {3, 3}, {0.7, 0.4}, {3, 0}};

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
    n.fill.resize(2 * N, 0);
    n.gz.assign(N, 0);
    vector<double> in(2 * N, 0);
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
    const double got = v[0] / m[0] - v[1] / m[1], want = 30.0 / (w * kSheet);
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
    n.fill.resize(2 * N, 0);
    n.gz.assign(N, 0);
    vector<double> b(2 * N, 0);
    auto radius = [&](int i) { return length({(i % n.nx + 0.5) * h - c.x, (i / n.nx + 0.5) * h - c.y}); };
    double in = 0, out = 0;
    for (int i = 0; i < N; i++) { if (radius(i) < 0.65) in++; if (radius(i) > 19 && n.fill[i] > 0) out += n.fill[i]; }
    for (int i = 0; i < N; i++) { if (radius(i) < 0.65) b[i] = 1 / in; if (radius(i) > 19 && n.fill[i] > 0) b[i] = -n.fill[i] / out; }
    ready(n);
    const Flow f = push(n, b);
    double v[2] = {}, m[2] = {};
    for (int i = 0; i < N; i++) for (int k = 0; k < 2; k++) if (std::fabs(radius(i) - (k ? 15 : 1)) < h) { v[k] += f.v[i]; m[k]++; }
    const double got = v[0] / m[0] - v[1] / m[1], want = std::log(15.0) / (2 * kPi * kSheet);
    std::printf("  round plate, from 1 to 15 mm:        %.4f mOhm, formula %.4f, off by %+.2f %%\n", got * 1e3, want * 1e3, (got / want - 1) * 100);
}

static void print_numbers(const Board& board, double h) {
    std::printf("The solver against formulas, cells of %.2f mm\n", h);
    for (double q : {0.0, 30.0, 45.0}) check_strip(q, h);
    check_ring(h);
    std::printf("\nCopper %.0f um, %.3f mOhm a square. Duty of the regulator at 24 V: %.3f\n\n", kThick * 1e6, 1e3 / kSheet, kDuty);
    const auto all = solve_board(board, h);
    for (const Solved& s : all) {
        const auto& pins = s.wiring.pins;
        const size_t last = pins.size() - 1;
        std::printf("%-5s %d x %d cells on two layers\n", s.wiring.net.c_str() + 1, s.copper.nx, s.copper.ny);
        for (size_t k = 0; k < last; k++) {
            const Flow& f = s.unit[k];
            std::printf("   1 A from %s to %s: %.3f mV, %.6f A crosses the border of the pin, %d rounds, residual %.0e\n", pins[k].name.c_str(), pins[last].name.c_str(),
                1e3 * (f.at[k] - f.at[last]), measured(s.copper, f, (int)k), f.rounds, f.residual);
        }
        // Swap the pin where the current enters with the one where the voltage is read: nothing may change.
        double worst = 0;
        for (size_t j = 0; j < last; j++) for (size_t k = 0; k < last; k++)
            worst = std::max(worst, std::fabs((s.unit[k].at[j] - s.unit[k].at[last]) - (s.unit[j].at[k] - s.unit[j].at[last])));
        if (last > 1) std::printf("   swapping the pins changes %.0e mV at most\n", worst * 1e3);
    }
    const Facts f = facts(all);
    std::printf("\nPer ampere of the fan and at 5 V: %.4f and %.4f A drawn, %.3f and %.3f mV lost on the way to the fan and back\n", f.input[0], f.input[1], f.lost[0] * 1e3, f.lost[1] * 1e3);
    std::printf("Heat in all copper: %.3f fan^2 + %.3f fan x out + %.3f out^2 mW\n\n", f.heat[0][0] * 1e3, (f.heat[0][1] + f.heat[1][0]) * 1e3, f.heat[1][1] * 1e3);
    std::printf("  fan   5 V    drawn     lost, summed   solved again    heat, summed   solved again\n");
    for (Amps set : kSettings) {
        const Reading a = reading(f, set), b = solved_directly(board, set, h);
        std::printf("  %.1f   %.1f   %6.3f A   %8.4f mV    %8.4f mV    %8.3f mW    %8.3f mW\n", set[0], set[1], a.input, a.lost * 1e3, b.lost * 1e3, a.heat * 1e3, b.heat * 1e3);
    }
}

// ------------------------------------------------------------------------------------------------
// 6. The fields for the page. Each cell of the page's grid takes in f x f cells of ours; the current through its right
//    face is the sum of theirs. All numbers are whole multiples of one small current, rounded so that nothing gets lost:
//    in every cell, what flows in flows out, exactly. So only the right faces and the places where current enters
//    or changes layers are stored; the page works out the lower faces while it reads.

struct Field { Amps per; vector<int> right, down, enters; };   // per: its amperes at a setting of the loads
struct Fields { string net; bool back; double x, y, h, unit; int nx, ny, layers; vector<Field> fields; };

static int below(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }

static Fields fields(const Solved& s, int f, double unit) {
    const Copper& c = s.copper;
    const int gx = (int)std::lround(c.x0 / c.h), gy = (int)std::lround(c.y0 / c.h), N = c.nx * c.ny;
    const int cx = below(gx, f) - 1, cy = below(gy, f) - 1;   // an empty cell all round
    Fields out{s.wiring.net, s.wiring.back, cx * f * c.h, cy * f * c.h, f * c.h, unit, below(gx + c.nx - 1, f) - cx + 2, below(gy + c.ny - 1, f) - cy + 2, s.wiring.back ? 2 : 1, {}};
    const int nx = out.nx, ny = out.ny, n = nx * ny;
    const auto& pins = s.wiring.pins;

    vector<Amps> per;
    if (pins.size() == 2) per = {pins[0].on};
    else for (int load = 0; load < 2; load++) {
        bool any = false;
        for (const Pin& p : pins) any = any || average(p, load) != 0;
        if (any) per.push_back({load == 0 ? 1.0 : 0.0, load == 1 ? 1.0 : 0.0});
    }
    for (size_t which = 0; which < per.size(); which++) {
        vector<double> amps;   // of each pin, for 1 A of this field
        for (const Pin& p : pins) amps.push_back(pins.size() == 2 ? (&p == &pins[0] ? 1 : -1) : average(p, per[which][1] == 1));
        const vector<double> b = spread(c, amps);
        vector<double> X(2 * n, 0), Y(2 * n, 0), D(2 * n, 0);
        for (int l = 0; l < 2; l++) for (int y = 0; y < c.ny; y++) for (int x = 0; x < c.nx; x++) {
            const int i = (l * c.ny + y) * c.nx + x, at = y * c.nx + x;
            double fx = 0, fy = 0, fz = 0;
            for (size_t k = 0; k < s.unit.size(); k++) if (amps[k] != 0) {
                fx += amps[k] * s.unit[k].fx[i];
                fy += amps[k] * s.unit[k].fy[i];
                fz += amps[k] * s.unit[k].fz[at];
            }
            // The supply's two layers are drawn as one: their currents add up.
            const int to = (out.layers == 2 ? l : 0) * n, me = (below(gy + y, f) - cy) * nx + below(gx + x, f) - cx;
            if ((gx + x + 1) % f == 0) X[to + me] += fx / unit;
            if ((gy + y + 1) % f == 0) Y[to + me] += fy / unit;
            D[to + me] += (b[l * N + at] + (out.layers == 2 ? (l ? fz : -fz) : 0)) / unit;
        }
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
            if (std::fabs(sum) > 0.4) fail("a piece of " + s.wiring.net + " does not balance");
        }
        // The rounding is a tiny current of its own. Let it flow through the same copper.
        Level L;
        L.nx = nx;
        L.ny = ny;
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
        Field field{per[which], vector<int>(2 * n, 0), vector<int>(2 * n, 0), enters};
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
        std::fprintf(stderr, "%-6s %d x %d x %d, unit %.2g mA, rounding at most %.2f units, %ld leaks\n", s.wiring.net.c_str(), nx, ny, out.layers, unit * 1e3, worst, leaks);
        if (leaks) fail("current leaves the copper");
        out.fields.push_back(std::move(field));
    }
    return out;
}

// ------------------------------------------------------------------------------------------------
// 7. The files

// The board's own drawing as paths in 1/100 mm from its top left corner: one filled path, and strokes by width.
static string paths(const vector<Shape>& shapes, Vec corner) {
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
    auto turned = [](vector<Vec> p) {
        double area = 0;
        for (size_t i = 0; i < p.size(); i++) { const Vec a = p[i], b = p[(i + 1) % p.size()]; area += a.x * b.y - b.x * a.y; }
        if (area < 0) std::reverse(p.begin(), p.end());
        return p;
    };
    string fill;
    std::map<long, string> strokes;
    std::map<long, vector<Vec>> open;   // a line that may go on
    auto done = [&](long w) { if (!open[w].empty()) trail(strokes[w], open[w], false); open[w].clear(); };
    for (const Shape& s : shapes) {
        const long w = std::lround(200 * s.r);
        if (!s.region.empty()) for (const auto& c : s.region) trail(fill, turned(c), true);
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
static string list(const std::initializer_list<double>& v, const char* format = "%.9g") {
    string s = "[";
    for (double x : v) s += (s.size() > 1 ? "," : "") + text(format, x);
    return s + "]";
}

static void save(const string& path, const string& bytes) {
    std::ofstream f(path, std::ios::binary);
    f.write(bytes.data(), (std::streamsize)bytes.size());
    if (!f) fail("cannot write " + path);
}

static void pack(const Board& board, const string& folder) {
    std::filesystem::create_directories(folder);
    const auto all = solve_board(board, 0.05);
    const Facts f = facts(all);
    const vector<Vec>& edge = board.outline[0].region[0];
    Vec corner{1e9, 1e9}, end{-1e9, -1e9};
    for (Vec p : edge) { corner = {std::min(corner.x, p.x), std::min(corner.y, p.y)}; end = {std::max(end.x, p.x), std::max(end.y, p.y)}; }

    save(folder + "/facts.json",
        "{\n  \"most\": " + list({kMost[0], kMost[1]}) +
        ",\n  \"input\": " + list({f.input[0], f.input[1]}) +
        ",\n  \"lost\": " + list({f.lost[0], f.lost[1]}) +
        ",\n  \"heat\": [" + list({f.heat[0][0], f.heat[0][1]}) + ", " + list({f.heat[1][0], f.heat[1][1]}) + "]\n}\n");

    std::map<string, bool> supply, back;
    for (const Solved& s : all) (s.wiring.back ? back : supply)[s.wiring.net] = true;
    auto pick = [&](const vector<Shape>& from, auto keep) { vector<Shape> v; for (const Shape& s : from) if (keep(s)) v.push_back(s); return paths(v, corner); };
    auto is_supply = [&](const Shape& s) { return supply.count(s.net) > 0; };
    auto is_back = [&](const Shape& s) { return back.count(s.net) > 0; };
    auto is_other = [&](const Shape& s) { return !supply.count(s.net) && !back.count(s.net); };
    vector<Shape> drilled;
    for (const Hole& o : board.holes) drilled.push_back({{o.c}, o.r, {}, "", ""});
    // The capacitors' dark halves are printed as hundreds of close strokes: they are drawn more quietly.
    auto left_out = [](const Shape& q) {
        for (Vec m : kLeftOut) {
            bool in = true;
            for (Vec p : q.region.empty() ? q.pts : q.region[0]) in = in && std::fabs(p.x - m.x) < 0.4 && std::fabs(p.y - m.y) < 0.5;
            if (in) return true;
        }
        return false;
    };
    vector<Shape> print, hatch;
    for (const Shape& a : board.silk) {
        if (left_out(a)) continue;
        int close = 0;
        if (a.pts.size() == 2 && std::fabs(a.pts[0].x - a.pts[1].x) < 1e-6)
            for (const Shape& b : board.silk)
                close += b.pts.size() == 2 && std::fabs(b.pts[0].x - b.pts[1].x) < 1e-6 && std::fabs(a.pts[0].x - b.pts[0].x) < 0.5 && std::fabs(a.pts[0].y - b.pts[0].y) < 8;
        (close > 12 ? hatch : print).push_back(a);
    }

    string head = "{\"size\":" + list({end.x - corner.x, end.y - corner.y}, "%g") + ",\"most\":" + list({kMost[0], kMost[1]});
    head += ",\"art\":{\"outline\":" + paths(board.outline, corner) + ",\"supply\":" + pick(board.top, is_supply) + ",\"back\":" + pick(board.top, is_back) + ",\"other\":" + pick(board.top, is_other);
    head += ",\"under\":" + pick(board.bottom, is_back) + ",\"underOther\":" + pick(board.bottom, [&](const Shape& s) { return !is_back(s); });
    head += ",\"pads\":" + pick(board.top, [](const Shape& s) { return !s.pad.empty(); });
    head += ",\"holes\":" + paths(drilled, corner) + ",\"print\":" + paths(print, corner) + ",\"hatch\":" + paths(hatch, corner) + "},\"ways\":[";
    bool first = true;
    for (const Way& w : ways()) {
        head += first ? "{" : ",{";
        first = false;
        head += "\"amps\":" + list({w.amps[0], w.amps[1]}, "%.6g") + ",\"back\":" + (w.back ? "true" : "false") + ",\"spread\":" + text("%g", w.spread) + ",\"soak\":" + text("%g", w.soak) + ",\"light\":" + text("%g", w.light) + ",\"open\":" + std::to_string(w.open) + ",\"route\":[";
        for (size_t i = 0; i < w.route.size(); i++) head += (i ? "," : "") + text("%.4g", w.route[i].x - corner.x) + "," + text("%.4g", w.route[i].y - corner.y);
        head += "]}";
    }
    head += "],\"labels\":[";
    first = true;
    for (const Label& l : kLabels) {
        head += string(first ? "" : ",") + "[\"" + l.text + "\"," + text("%g", l.at.x - corner.x) + "," + text("%g", l.at.y - corner.y) + "," + std::to_string(l.side) + "]";
        first = false;
    }
    head += "],\"grids\":[";
    string planes;
    first = true;
    for (const Solved& s : all) {
        const Fields g = s.wiring.back ? fields(s, 4, 1e-5) : fields(s, 2, 5e-5);
        head += first ? "{" : ",{";
        first = false;
        head += "\"back\":" + string(g.back ? "true" : "false") + ",\"x\":" + text("%.4g", g.x - corner.x) + ",\"y\":" + text("%.4g", g.y - corner.y) + ",\"h\":" + text("%g", g.h) + ",\"nx\":" + std::to_string(g.nx) + ",\"ny\":" + std::to_string(g.ny) + ",\"layers\":" + std::to_string(g.layers) + ",\"unit\":" + text("%g", g.unit) + ",\"per\":[";
        for (size_t i = 0; i < g.fields.size(); i++) head += (i ? "," : "") + list({g.fields[i].per[0], g.fields[i].per[1]});
        head += "]}";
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
    if (what == "numbers") print_numbers(board, 0.05);
    if (what == "settings") {
        std::printf("[\n");
        for (size_t i = 0; i < kSettings.size(); i++) {
            const Amps set = kSettings[i];
            const Reading r = solved_directly(board, set, 0.05);
            std::printf("  { \"set\": [%g, %g], \"input\": %.6g, \"lost\": %.6g, \"heat\": %.6g }%s\n", set[0], set[1], r.input, r.lost, r.heat, i + 1 < kSettings.size() ? "," : "");
        }
        std::printf("]\n");
    }
    if (what == "pack") pack(board, argv[3]);
    std::fprintf(stderr, "%.1f s\n", now() - start);
}
