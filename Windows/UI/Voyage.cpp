#include "Voyage.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <type_traits>

#if defined(_MSC_VER)
// The shader's constants are doubles to a C++ compiler; everything is stored as float.
#pragma warning(disable : 4244 4305 4838 4267)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wfloat-conversion"
#pragma GCC diagnostic ignored "-Wparentheses"
#pragma GCC diagnostic ignored "-Wunused-function"
#endif

// What body.glsl takes from its language: vectors of two, three and four, and the arithmetic on them.
namespace {

template <class T> struct V2 {
    T x{}, y{};
    V2() = default;
    explicit V2(T a) : x(a), y(a) {}
    V2(T a, T b) : x(a), y(b) {}
    template <class U> explicit V2(V2<U> v) : x(T(v.x)), y(T(v.y)) {}
    V2 YX() const { return {y, x}; }
};

template <class T> struct V3 {
    T x{}, y{}, z{};
    V3() = default;
    explicit V3(T a) : x(a), y(a), z(a) {}
    V3(T a, T b, T c) : x(a), y(b), z(c) {}
    V3(V2<T> v, T c) : x(v.x), y(v.y), z(c) {}
    template <class U> explicit V3(V3<U> v) : x(T(v.x)), y(T(v.y)), z(T(v.z)) {}
    V2<T> XY() const { return {x, y}; }
};

struct vec4 {
    float x, y, z, w;
    V2<float> XY() const { return {x, y}; }
    V3<float> XYZ() const { return {x, y, z}; }
};

using vec2 = V2<float>;
using vec3 = V3<float>;
using ivec2 = V2<int>;
using ivec3 = V3<int>;
using uvec3 = V3<uint32_t>;

struct mat2 {
    vec2 a, b; // columns
    mat2(float p, float q, float r, float s) : a(p, q), b(r, s) {}
    friend vec2 operator*(const mat2 &m, vec2 v) { return {m.a.x * v.x + m.b.x * v.y, m.a.y * v.x + m.b.y * v.y}; }
};

template <class T> struct Same { using type = T; };
template <class T> using As = typename Same<T>::type; // a literal of another type takes the vector's

#define EACH(op)                                                                                                       \
    template <class T> V2<T> operator op(V2<T> a, V2<T> b) { return {T(a.x op b.x), T(a.y op b.y)}; }                  \
    template <class T> V2<T> operator op(V2<T> a, As<T> b) { return {T(a.x op b), T(a.y op b)}; }                      \
    template <class T> V2<T> operator op(As<T> a, V2<T> b) { return {T(a op b.x), T(a op b.y)}; }                      \
    template <class T> V3<T> operator op(V3<T> a, V3<T> b) { return {T(a.x op b.x), T(a.y op b.y), T(a.z op b.z)}; }   \
    template <class T> V3<T> operator op(V3<T> a, As<T> b) { return {T(a.x op b), T(a.y op b), T(a.z op b)}; }         \
    template <class T> V3<T> operator op(As<T> a, V3<T> b) { return {T(a op b.x), T(a op b.y), T(a op b.z)}; }         \
    template <class T, class U> V2<T> &operator op##=(V2<T> &a, U b) { return a = a op b; }                            \
    template <class T, class U> V3<T> &operator op##=(V3<T> &a, U b) { return a = a op b; }
EACH(+)
EACH(-)
EACH(*)
EACH(/)
EACH(^)
EACH(>>)
#undef EACH
template <class T> V2<T> operator-(V2<T> a) { return {-a.x, -a.y}; }
template <class T> V3<T> operator-(V3<T> a) { return {-a.x, -a.y, -a.z}; }

// One name for a number and, part by part, for a vector.
#define EVERY(name)                                                                                                    \
    inline float name(float v) { return std::name(v); }                                                                \
    inline float name(double v) { return std::name(float(v)); }                                                        \
    inline vec2 name(vec2 v) { return {std::name(v.x), std::name(v.y)}; }                                              \
    inline vec3 name(vec3 v) { return {std::name(v.x), std::name(v.y), std::name(v.z)}; }
EVERY(floor)
EVERY(abs)
EVERY(exp)
EVERY(sin)
EVERY(cos)
EVERY(sqrt)
EVERY(log)
EVERY(asin)
#undef EVERY
inline int abs(int v) { return v < 0 ? -v : v; }
inline ivec2 abs(ivec2 v) { return {abs(v.x), abs(v.y)}; }
inline float fract(float v) { return v - floor(v); }
inline vec2 fract(vec2 v) { return v - floor(v); }
inline vec3 fract(vec3 v) { return v - floor(v); }
inline float atan(float y, float x) { return std::atan2(y, x); }
inline float atan(float v) { return std::atan(v); }
inline float pow(float a, float b) { return std::pow(a, b); }
inline vec3 pow(vec3 a, vec3 b) { return {std::pow(a.x, b.x), std::pow(a.y, b.y), std::pow(a.z, b.z)}; }
inline float mod(float a, float b) { return a - b * floor(a / b); }
inline float sign(float v) { return v > 0 ? 1.f : v < 0 ? -1.f : 0.f; }
inline float step(float edge, float v) { return v < edge ? 0.f : 1.f; }
// Two whole numbers give a whole number; anything else a float.
template <class A, class B> using Number = std::enable_if_t<std::is_arithmetic_v<A> && std::is_arithmetic_v<B>,
                                                            std::conditional_t<std::is_same_v<A, int> && std::is_same_v<B, int>, int, float>>;
template <class A, class B> Number<A, B> min(A a, B b) { using N = Number<A, B>; return N(a) < N(b) ? N(a) : N(b); }
template <class A, class B> Number<A, B> max(A a, B b) { using N = Number<A, B>; return N(a) > N(b) ? N(a) : N(b); }
template <class A, class B, class C> auto clamp(A v, B a, C b) -> decltype(min(max(v, a), b)) { return min(max(v, a), b); }
inline vec3 min(vec3 a, vec3 b) { return {min(a.x, b.x), min(a.y, b.y), min(a.z, b.z)}; }
inline vec3 max(vec3 a, vec3 b) { return {max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)}; }
inline vec3 clamp(vec3 v, float a, float b) { return {clamp(v.x, a, b), clamp(v.y, a, b), clamp(v.z, a, b)}; }
inline float mix(float a, float b, float k) { return a + (b - a) * k; }
inline vec2 mix(vec2 a, vec2 b, float k) { return a + (b - a) * k; }
inline vec3 mix(vec3 a, vec3 b, float k) { return a + (b - a) * k; }
inline vec3 mix(vec3 a, vec3 b, vec3 k) { return a + (b - a) * k; }
inline float dot(vec2 a, vec2 b) { return a.x * b.x + a.y * b.y; }
inline float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline vec3 cross(vec3 a, vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(vec2 v) { return std::sqrt(dot(v, v)); }
inline float length(vec3 v) { return std::sqrt(dot(v, v)); }
inline float distance(vec2 a, vec2 b) { return length(a - b); }
inline float distance(vec3 a, vec3 b) { return length(a - b); }
inline vec2 normalize(vec2 v) { return v / length(v); }
inline vec3 normalize(vec3 v) { return v / length(v); }

#define TABLE(type, name, n) constexpr type name[n] =
#define LIST6(a, b, c, d, e, f) {a, b, c, d, e, f}
#define LIST9(a, b, c, d, e, f, g, h, i) {a, b, c, d, e, f, g, h, i}
#define LIST16(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p) {a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p}
// The uniforms and the few things picture() works out once are members, as for Metal.
#define SCENE struct Scene { const vec4 *voyage; explicit Scene(const vec4 *uniforms) : voyage(uniforms) {}
#define xy XY()
#define xyz XYZ()
#define yx YX()
#include "../../Engine/closed/crates/meowpuut-voyage/src/shader/body.glsl"
};
#undef xy
#undef xyz
#undef yx

} // namespace

namespace meowpuut::ui {

Voyage::Voyage(int width, int height) : width_(width), height_(height), row_(height) {
    MPVoyageLayout layout{};
    layout.struct_size = sizeof layout;
    layout.width = static_cast<float>(width);
    layout.height = static_cast<float>(height);
    layout.cell = 1;
    layout.count_x = layout.count_y = std::numeric_limits<float>::quiet_NaN();
    // The cats have no key to sit on here: they look over the bar, which is the picture's lower edge.
    layout.bar = {0, layout.height, layout.width, 0};
    voyage_.reset(mp_voyage_create(&layout));
    if (!voyage_) throw std::runtime_error("Unable to create the flight");
    next_.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
}

void Voyage::react(CandidateList::Act act) {
    if (act == CandidateList::Act::Rest) return;
    const std::uint32_t kind = act == CandidateList::Act::Choose   ? MP_VOYAGE_PRESS_CANDIDATE
                               : act == CandidateList::Act::Delete ? MP_VOYAGE_PRESS_DELETE : MP_VOYAGE_PRESS_OTHER;
    mp_voyage_press(voyage_.get(), kind, 0, static_cast<float>(width_) / 2, static_cast<float>(height_) / 2);
}

void Voyage::begin(const MPVoyageMoment &moment) {
    if (mp_voyage_step(voyage_.get(), &moment, &frame_, sizeof frame_) == MP_VOYAGE_OK) row_ = 0;
}

bool Voyage::draw(double ms) {
    const auto start = std::chrono::steady_clock::now();
    const auto *uniforms = reinterpret_cast<const vec4 *>(frame_.uniforms);
    while (row_ < height_) {
        const std::size_t first = static_cast<std::size_t>(row_) * static_cast<std::size_t>(width_);
        for (int x = 0; x < width_; ++x) {
            const std::size_t cell = first + static_cast<std::size_t>(x);
            // The paper is premultiplied: where it covers a cell the sky is not asked for.
            const std::uint8_t *paper = frame_.paper[cell];
            vec3 sky;
            if (paper[3] != 255) {
                Scene scene{uniforms};
                sky = scene.picture({static_cast<float>(x) + .5f, static_cast<float>(row_) + .5f}) * static_cast<float>(255 - paper[3]);
            }
            const auto part = [](float under, int over) {
                return static_cast<std::uint32_t>(std::clamp(static_cast<int>(std::lround(under)) + over, 0, 255));
            };
            next_[cell] = 0xFF000000u | part(sky.x, paper[0]) << 16 | part(sky.y, paper[1]) << 8 | part(sky.z, paper[2]);
        }
        if (++row_ < height_ && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() > ms) return false;
    }
    whole_ = next_;
    return true;
}

} // namespace meowpuut::ui
