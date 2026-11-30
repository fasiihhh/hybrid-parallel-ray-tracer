#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef RT_HAS_OPENMP
#include <omp.h>
#endif
#ifdef RT_HAS_MPI
#include <mpi.h>
#endif

using std::vector;
constexpr double EPS = 1e-5, INF = 1e30, PI = 3.14159265358979323846;
double wall_seconds() {
  static const auto origin = std::chrono::steady_clock::now();
  return std::chrono::duration<double>(std::chrono::steady_clock::now() -
                                       origin)
      .count();
}
struct Vec {
  double x = 0, y = 0, z = 0;
  Vec operator+(Vec b) const { return {x + b.x, y + b.y, z + b.z}; }
  Vec operator-(Vec b) const { return {x - b.x, y - b.y, z - b.z}; }
  Vec operator-() const { return {-x, -y, -z}; }
  Vec operator*(double k) const { return {x * k, y * k, z * k}; }
  Vec operator/(double k) const { return {x / k, y / k, z / k}; }
  Vec &operator+=(Vec b) {
    x += b.x;
    y += b.y;
    z += b.z;
    return *this;
  }
  double dot(Vec b) const { return x * b.x + y * b.y + z * b.z; }
  Vec cross(Vec b) const {
    return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
  }
  double length() const { return std::sqrt(dot(*this)); }
  Vec normalized() const {
    double n = length();
    return n > 0 ? *this / n : *this;
  }
};
Vec operator*(double k, Vec v) { return v * k; }
Vec clamp01(Vec v) {
  return {std::clamp(v.x, 0.0, 1.0), std::clamp(v.y, 0.0, 1.0),
          std::clamp(v.z, 0.0, 1.0)};
}
struct Ray {
  Vec origin, direction;
};
struct Material {
  Vec color{.7, .7, .7};
  double mirror = 0, transmission = 0, ior = 1.5, shininess = 48;
};
struct Hit {
  double t = INF;
  Vec point, normal;
  int material = -1;
  bool front_face = true;
};
// A primitive is either a sphere or a triangle. Both kinds expose the same
// ray-intersection interface, so the BVH does not need to know the shape type.
struct Primitive {
  enum class Kind { Sphere, Triangle } kind = Kind::Sphere;
  Vec a{}, b{}, c{};
  int material = 0;
  bool intersect(Ray r, double limit, Hit &h) const {
    double t = INF;
    Vec n;
    if (kind == Kind::Sphere) {
      Vec oc = r.origin - a;
      double hb = oc.dot(r.direction), d = hb * hb - oc.dot(oc) + b.x * b.x;
      if (d < 0)
        return false;
      double s = std::sqrt(d);
      t = -hb - s;
      if (t < EPS)
        t = -hb + s;
      if (t < EPS || t >= limit)
        return false;
      n = (r.origin + r.direction * t - a).normalized();
    } else {
      Vec e1 = b - a, e2 = c - a, p = r.direction.cross(e2);
      double det = e1.dot(p);
      if (std::abs(det) < EPS)
        return false;
      double inv = 1 / det;
      Vec tv = r.origin - a;
      double u = tv.dot(p) * inv;
      if (u < 0 || u > 1)
        return false;
      Vec q = tv.cross(e1);
      double v = r.direction.dot(q) * inv;
      if (v < 0 || u + v > 1)
        return false;
      t = e2.dot(q) * inv;
      if (t < EPS || t >= limit)
        return false;
      n = e1.cross(e2).normalized();
    }
    h.t = t;
    h.point = r.origin + r.direction * t;
    h.front_face = r.direction.dot(n) < 0;
    h.normal = h.front_face ? n : -n;
    h.material = material;
    return true;
  }
};
// Axis-aligned bounding boxes let the BVH reject groups of primitives cheaply.
struct Aabb {
  Vec lo{INF, INF, INF}, hi{-INF, -INF, -INF};
  void expand(Vec p) {
    lo.x = std::min(lo.x, p.x);
    lo.y = std::min(lo.y, p.y);
    lo.z = std::min(lo.z, p.z);
    hi.x = std::max(hi.x, p.x);
    hi.y = std::max(hi.y, p.y);
    hi.z = std::max(hi.z, p.z);
  }
  bool intersect(Ray r, double limit) const {
    double a = 0, b = limit;
    for (int i = 0; i < 3; i++) {
      double o = i == 0   ? r.origin.x
                 : i == 1 ? r.origin.y
                          : r.origin.z,
             d = i == 0   ? r.direction.x
                 : i == 1 ? r.direction.y
                          : r.direction.z,
             mn = i == 0   ? lo.x
                  : i == 1 ? lo.y
                           : lo.z,
             mx = i == 0   ? hi.x
                  : i == 1 ? hi.y
                           : hi.z;
      if (std::abs(d) < 1e-12) {
        if (o < mn || o > mx)
          return false;
        continue;
      }
      double t0 = (mn - o) / d, t1 = (mx - o) / d;
      if (t0 > t1)
        std::swap(t0, t1);
      a = std::max(a, t0);
      b = std::min(b, t1);
      if (a > b)
        return false;
    }
    return true;
  }
};
struct BvhNode {
  Aabb box;
  int left = -1, right = -1;
  vector<int> ids;
};
// Scene owns materials, primitives, the light, and the CPU-built BVH.
struct Scene {
  vector<Primitive> p;
  vector<Material> m;
  vector<BvhNode> bvh;
  Vec light{4, 8, -4};
  int sphere(Vec c, double r, int mat) {
    p.push_back({Primitive::Kind::Sphere, c, {r, 0, 0}, {}, mat});
    return int(p.size()) - 1;
  }
  int triangle(Vec a, Vec b, Vec c, int mat) {
    p.push_back({Primitive::Kind::Triangle, a, b, c, mat});
    return int(p.size()) - 1;
  }
  int build(vector<int> ids) {
    BvhNode n;
    for (int id : ids) {
      auto &q = p[id];
      if (q.kind == Primitive::Kind::Sphere) {
        Vec r{q.b.x, q.b.x, q.b.x};
        n.box.expand(q.a - r);
        n.box.expand(q.a + r);
      } else {
        n.box.expand(q.a);
        n.box.expand(q.b);
        n.box.expand(q.c);
      }
    }
    int at = int(bvh.size());
    bvh.push_back(n);
    if (ids.size() <= 4) {
      bvh[at].ids = std::move(ids);
      return at;
    }
    Vec e = n.box.hi - n.box.lo;
    int axis = e.y > e.x ? (e.z > e.y ? 2 : 1) : (e.z > e.x ? 2 : 0);
    auto center = [&](int id) {
      auto &q = p[id];
      return q.kind == Primitive::Kind::Sphere ? q.a : (q.a + q.b + q.c) / 3;
    };
    std::sort(ids.begin(), ids.end(), [&](int a, int b) {
      Vec x = center(a), y = center(b);
      return (axis == 0   ? x.x
              : axis == 1 ? x.y
                          : x.z) < (axis == 0   ? y.x
                                    : axis == 1 ? y.y
                                                : y.z);
    });
    size_t mid = ids.size() / 2;
    bvh[at].left = build(vector<int>(ids.begin(), ids.begin() + mid));
    bvh[at].right = build(vector<int>(ids.begin() + mid, ids.end()));
    return at;
  }
  void finish() {
    bvh.clear();
    vector<int> ids(p.size());
    for (size_t i = 0; i < ids.size(); i++)
      ids[i] = int(i);
    if (!ids.empty())
      build(std::move(ids));
  }
  void demo() {
    m = {{{.72, .12, .08}, .15, 0, 1.5, 64},
         {{.08, .25, .78}, .35, 0, 1.5, 96},
         {{.92, .95, 1}, .05, .9, 1.5, 80},
         {{.72, .72, .72}, 0, 0, 1.5, 32},
         {{.95, .62, .12}, .05, 0, 1.5, 64}};
    sphere({-2, 0, 5}, 1, 0);
    sphere({0, 0, 5}, 1, 2);
    sphere({2, 0, 5}, 1, 1);
    triangle({-4, -1, 7}, {0, 3, 7}, {4, -1, 7}, 4);
    sphere({0, -1002, 5}, 1000, 3);
  }
  void complex() {
    m = {{{.65, .15, .1}, .15, 0, 1.5, 48},
         {{.1, .25, .72}, .25, 0, 1.5, 64},
         {{.8, .8, .85}, .4, 0, 1.5, 80},
         {{.6, .6, .6}, 0, 0, 1.5, 32}};
    sphere({0, -1002, 8}, 1000, 3);
    for (int z = 0; z < 25; z++)
      for (int x = 0; x < 25; x++) {
        double j = (x * 17 + z * 31) % 11 / 100.;
        sphere({(x - 12) * .55, -.45 + j, 4.5 + z * .55}, .22, (x + z) % 3);
      }
  }
  bool intersect(Ray r, double limit, Hit &h, bool brute) const {
    bool found = false;
    if (brute) {
      for (auto &q : p)
        if (q.intersect(r, limit, h)) {
          limit = h.t;
          found = true;
        }
    } else {
      auto visit = [&](auto &&self, int at, double lim) -> bool {
        if (at < 0 || !bvh[at].box.intersect(r, lim))
          return false;
        bool ok = false;
        for (int id : bvh[at].ids)
          if (p[id].intersect(r, lim, h)) {
            lim = h.t;
            ok = true;
          }
        if (bvh[at].left >= 0)
          ok = self(self, bvh[at].left, ok ? h.t : lim) || ok;
        if (bvh[at].right >= 0)
          ok = self(self, bvh[at].right, ok ? h.t : lim) || ok;
        return ok;
      };
      if (!bvh.empty())
        found = visit(visit, 0, limit);
    }
    return found;
  }
};
struct Camera {
  double fov = 55;
  int w = 640, h = 360;
  Ray ray(double px, double py) const {
    double scale = std::tan(fov * PI / 360), aspect = double(w) / h;
    return {{0, 0, 0},
            Vec{(2 * px - 1) * aspect * scale, (1 - 2 * py) * scale, 1}
                .normalized()};
  }
};
struct Config {
  int w = 640, h = 360, spp = 1, depth = 4, tile = 32, threads = 0;
  double fov = 55;
  std::string mode = "seq", scene = "demo", out = "render.ppm", csv, metrics,
              brute;
};
// Recursive ray evaluation: direct Blinn-Phong light, shadow ray, reflection,
// and refraction. The brute flag is used only for the BVH comparison
// experiment.
Vec trace(Scene const &s, Ray r, int depth, std::mt19937 &g, bool brute) {
  if (depth <= 0)
    return {};
  Hit h;
  if (!s.intersect(r, INF, h, brute)) {
    double t = .5 * (r.direction.y + 1);
    return Vec{.03, .04, .07} * (1 - t) + Vec{.12, .18, .32} * t;
  }
  auto &mat = s.m[h.material];
  Vec to = s.light - h.point, L = to.normalized(),
      V = (-r.direction).normalized();
  Hit block;
  bool visible = !s.intersect({h.point + h.normal * EPS, L}, to.length() - EPS,
                              block, brute);
  Vec color = mat.color * .06;
  if (visible) {
    double diff = std::max(0., h.normal.dot(L));
    double spec = std::pow(std::max(0., h.normal.dot((L + V).normalized())),
                           mat.shininess);
    color += mat.color * (diff * .82) + Vec{1, 1, 1} * (spec * .25);
  }
  if (mat.mirror > 0) {
    Vec d =
        (r.direction - h.normal * 2 * r.direction.dot(h.normal)).normalized();
    color = color * (1 - mat.mirror) +
            trace(s, {h.point + h.normal * EPS, d}, depth - 1, g, brute) *
                mat.mirror;
  }
  if (mat.transmission > 0) {
    double eta = h.front_face ? 1 / mat.ior : mat.ior,
           cos = std::min((-r.direction).dot(h.normal), 1.),
           sin = std::sqrt(std::max(0., 1 - cos * cos)), k = eta * sin;
    color = color * (1 - mat.transmission);
    if (k > 1) {
      Vec reflected = r.direction - h.normal * 2 * r.direction.dot(h.normal);
      color += trace(s, {h.point + h.normal * EPS, reflected.normalized()},
                     depth - 1, g, brute) *
               mat.transmission;
    } else {
      double co = std::sqrt(std::max(0., 1 - k * k));
      Vec d = r.direction * eta + h.normal * (eta * cos - co);
      double fresnel = std::pow(1 - cos, 5);
      color += trace(s, {h.point - h.normal * EPS, d.normalized()}, depth - 1,
                     g, brute) *
               mat.transmission * (1 - fresnel);
    }
  }
  return clamp01(color);
}
uint32_t pixel_seed(int x, int y, int sample) {
  uint32_t h = 2166136261u;
  for (uint32_t v : {uint32_t(x), uint32_t(y), uint32_t(sample), 0x9e3779b9u}) {
    h ^= v;
    h *= 16777619u;
  }
  return h;
}
// Render a compact region. MPI workers call this for one tile/row range, while
// sequential/OpenMP modes call it once for the complete image.
vector<unsigned char> render(const Scene &s, const Config &c, const Camera &cam,
                             int x0, int y0, int x1, int y1, double &seconds) {
  int w = x1 - x0, h = y1 - y0;
  vector<unsigned char> im(size_t(w) * h * 3);
  auto start = std::chrono::steady_clock::now();
  auto pixel = [&](int x, int y) {
    Vec sum;
    std::uniform_real_distribution<double> dist(0, 1);
    for (int sample = 0; sample < c.spp; sample++) {
      std::mt19937 rng(pixel_seed(x, y, sample));
      double jx = c.spp == 1 ? .5 : dist(rng), jy = c.spp == 1 ? .5 : dist(rng);
      sum += trace(s, cam.ray((x + jx) / double(c.w), (y + jy) / double(c.h)),
                   c.depth, rng, c.brute == "true");
    }
    return clamp01(sum / c.spp);
  };
#ifdef RT_HAS_OPENMP
  if (c.mode == "omp" || c.mode == "hybrid" || c.mode == "static") {
    if (c.threads > 0)
      omp_set_num_threads(c.threads);
#pragma omp parallel for collapse(2) schedule(dynamic)
    for (int y = y0; y < y1; y++)
      for (int x = x0; x < x1; x++) {
        Vec q = pixel(x, y);
        size_t i = (size_t(y - y0) * w + x - x0) * 3;
        im[i] = uint8_t(q.x * 255);
        im[i + 1] = uint8_t(q.y * 255);
        im[i + 2] = uint8_t(q.z * 255);
      }
    seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
            .count();
    return im;
  }
#endif
  for (int y = y0; y < y1; y++) {
    for (int x = x0; x < x1; x++) {
      Vec q = pixel(x, y);
      size_t i = (size_t(y - y0) * w + x - x0) * 3;
      im[i] = uint8_t(q.x * 255);
      im[i + 1] = uint8_t(q.y * 255);
      im[i + 2] = uint8_t(q.z * 255);
    }
  }
  seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
          .count();
  return im;
}
void write_ppm(std::string f, int w, int h, vector<unsigned char> const &im) {
  std::ofstream o(f, std::ios::binary);
  if (!o)
    throw std::runtime_error("cannot open output image: " + f);
  o << "P6\n" << w << ' ' << h << "\n255\n";
  o.write(reinterpret_cast<char const *>(im.data()),
          std::streamsize(im.size()));
  if (!o)
    throw std::runtime_error("failed while writing output image: " + f);
}
Config args(int n, char **a) {
  Config c;
  for (int i = 1; i < n; i++) {
    std::string k = a[i];
    auto val = [&] {
      if (i + 1 >= n)
        throw std::runtime_error("missing value for " + k);
      return std::string(a[++i]);
    };
    if (k == "--mode")
      c.mode = val();
    else if (k == "--scene")
      c.scene = val();
    else if (k == "--width")
      c.w = std::stoi(val());
    else if (k == "--height")
      c.h = std::stoi(val());
    else if (k == "--spp")
      c.spp = std::stoi(val());
    else if (k == "--depth")
      c.depth = std::stoi(val());
    else if (k == "--fov")
      c.fov = std::stod(val());
    else if (k == "--tile")
      c.tile = std::stoi(val());
    else if (k == "--threads")
      c.threads = std::stoi(val());
    else if (k == "--output")
      c.out = val();
    else if (k == "--csv")
      c.csv = val();
    else if (k == "--metrics")
      c.metrics = val();
    else if (k == "--brute")
      c.brute = "true";
    else if (k == "--help") {
      std::cout
          << "--mode seq|omp|static|hybrid --scene demo|complex --width N "
             "--height N --spp N --depth N --fov degrees --tile N --threads N "
             "--brute --output file --csv file --metrics file\n";
      std::exit(0);
    } else
      throw std::runtime_error("unknown argument: " + k);
  }
  if (c.w < 1 || c.h < 1 || c.w > 7680 || c.h > 4320 || c.spp < 1 ||
      c.depth < 0 || c.depth > 16 || c.fov <= 1 || c.fov >= 179 || c.tile < 1 ||
      c.tile > 1024 || c.threads < 0)
    throw std::runtime_error("invalid rendering argument");
  if (c.mode != "seq" && c.mode != "omp" && c.mode != "static" &&
      c.mode != "hybrid")
    throw std::runtime_error("unsupported mode: " + c.mode);
  if (c.scene != "demo" && c.scene != "complex")
    throw std::runtime_error("unsupported scene: " + c.scene);
#ifndef RT_HAS_OPENMP
  if (c.mode == "omp" || c.mode == "hybrid" || c.threads > 0)
    throw std::runtime_error(
        "OpenMP mode/threads requested, but this build has no OpenMP support");
#endif
  return c;
}
// MPI rank 0 owns final image assembly. Static mode gives each rank one region;
// hybrid mode keeps rank 0 as a dispatcher and workers request tiles
// dynamically.
int main(int argc, char **argv) {
  try {
    Config c = args(argc, argv);
#ifdef RT_HAS_MPI
    MPI_Init(&argc, &argv);
    int rank = 0, ranks = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &ranks);
#else
    int rank = 0, ranks = 1;
    if (c.mode == "static" || c.mode == "hybrid")
      throw std::runtime_error("MPI mode requested but this build has no MPI");
#endif
#ifdef RT_HAS_OPENMP
    if (c.mode != "seq" && c.threads == 0)
      c.threads = omp_get_max_threads();
#endif
    Scene s;
    double scene_start = wall_seconds();
    if (c.scene == "complex")
      s.complex();
    else
      s.demo();
    double scene_seconds = wall_seconds() - scene_start;
    double bvh_start = wall_seconds();
    s.finish();
    double bvh_seconds = wall_seconds() - bvh_start;
    Camera cam{c.fov, c.w, c.h};
    vector<unsigned char> image;
    if (rank == 0 || ranks == 1)
      image.resize(size_t(c.w) * c.h * 3);
    double render_seconds = 0, comm = 0, worker_idle = 0, dispatcher_wait = 0;
#ifdef RT_HAS_MPI
    MPI_Barrier(MPI_COMM_WORLD);
#endif
    double phase_start = wall_seconds();
    if ((c.mode == "static" || c.mode == "hybrid") && ranks > 1) {
#ifdef RT_HAS_MPI
      if (c.mode == "static") {
        if (rank == 0) {
          int workers = ranks - 1;
          vector<std::array<int, 2>> jobs(workers);
          vector<MPI_Request> job_requests(workers), result_requests(workers);
          vector<vector<unsigned char>> buffers(workers);
          for (int w = 0; w < workers; w++) {
            jobs[w] = {c.h * (w + 1) / ranks, c.h * (w + 2) / ranks};
            MPI_Isend(jobs[w].data(), 2, MPI_INT, w + 1, 20, MPI_COMM_WORLD,
                      &job_requests[w]);
          }
          auto own = render(s, c, cam, 0, 0, c.w, c.h / ranks, render_seconds);
          std::copy(own.begin(), own.end(), image.begin());
          MPI_Waitall(workers, job_requests.data(), MPI_STATUSES_IGNORE);
          for (int w = 0; w < workers; w++) {
            int h = jobs[w][1] - jobs[w][0];
            buffers[w].resize(size_t(c.w) * h * 3);
            MPI_Irecv(buffers[w].data(), int(buffers[w].size()),
                      MPI_UNSIGNED_CHAR, w + 1, 21, MPI_COMM_WORLD,
                      &result_requests[w]);
          }
          double receive_start = wall_seconds();
          MPI_Waitall(workers, result_requests.data(), MPI_STATUSES_IGNORE);
          comm += wall_seconds() - receive_start;
          for (int w = 0; w < workers; w++)
            std::copy(buffers[w].begin(), buffers[w].end(),
                      image.begin() + size_t(jobs[w][0]) * c.w * 3);
        } else {
          int job[2];
          double wait_start = wall_seconds();
          MPI_Recv(job, 2, MPI_INT, 0, 20, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
          worker_idle += wall_seconds() - wait_start;
          auto tile = render(s, c, cam, 0, job[0], c.w, job[1], render_seconds);
          MPI_Request request;
          double send_start = wall_seconds();
          MPI_Isend(tile.data(), int(tile.size()), MPI_UNSIGNED_CHAR, 0, 21,
                    MPI_COMM_WORLD, &request);
          MPI_Wait(&request, MPI_STATUS_IGNORE);
          comm += wall_seconds() - send_start;
        }
      } else {
        int cols = (c.w + c.tile - 1) / c.tile,
            rows = (c.h + c.tile - 1) / c.tile, total = cols * rows, next = 0,
            done = 0;
        if (rank == 0) {
          // One request per active worker stays outstanding. MPI_Waitany lets
          // the dispatcher accept whichever worker finishes first.
          // Outgoing job buffers and incoming result headers must be distinct:
          // both requests can remain active at the same time.
          vector<std::array<int, 4>> outgoing_jobs(ranks);
          vector<std::array<int, 4>> incoming_headers(ranks);
          vector<MPI_Request> job_requests(ranks, MPI_REQUEST_NULL),
              header_requests(ranks, MPI_REQUEST_NULL);
          auto send_job = [&](int worker, std::array<int, 4> job) {
            outgoing_jobs[worker] = job;
            MPI_Isend(outgoing_jobs[worker].data(), 4, MPI_INT, worker, 30,
                      MPI_COMM_WORLD, &job_requests[worker]);
          };
          for (int worker = 1; worker < ranks && next < total; worker++) {
            int tx = next % cols, ty = next++ / cols;
            send_job(worker, {tx * c.tile, ty * c.tile,
                              std::min(c.w, (tx + 1) * c.tile),
                              std::min(c.h, (ty + 1) * c.tile)});
            MPI_Irecv(incoming_headers[worker].data(), 4, MPI_INT, worker, 31,
                      MPI_COMM_WORLD, &header_requests[worker]);
          }
          std::array<int, 4> stop{-1, -1, -1, -1};
          for (int worker = 1 + std::min(ranks - 1, total); worker < ranks;
               worker++) {
            outgoing_jobs[worker] = stop;
            MPI_Isend(outgoing_jobs[worker].data(), 4, MPI_INT, worker, 30,
                      MPI_COMM_WORLD, &job_requests[worker]);
          }
          while (done < total) {
            int source;
            MPI_Status status;
            double wait_start = wall_seconds();
            MPI_Waitany(ranks, header_requests.data(), &source, &status);
            dispatcher_wait += wall_seconds() - wait_start;
            if (source == MPI_UNDEFINED)
              break;
            int width =
                    incoming_headers[source][2] - incoming_headers[source][0],
                height =
                    incoming_headers[source][3] - incoming_headers[source][1];
            vector<unsigned char> tile(size_t(width) * height * 3);
            MPI_Request tile_request;
            double receive_start = wall_seconds();
            MPI_Irecv(tile.data(), int(tile.size()), MPI_UNSIGNED_CHAR, source,
                      32, MPI_COMM_WORLD, &tile_request);
            MPI_Wait(&tile_request, MPI_STATUS_IGNORE);
            comm += wall_seconds() - receive_start;
            for (int y = 0; y < height; y++)
              std::copy(tile.begin() + size_t(y) * width * 3,
                        tile.begin() + size_t(y + 1) * width * 3,
                        image.begin() +
                            size_t(incoming_headers[source][1] + y) * c.w * 3 +
                            incoming_headers[source][0] * 3);
            done++;
            MPI_Wait(&job_requests[source], MPI_STATUS_IGNORE);
            if (next < total) {
              int tx = next % cols, ty = next++ / cols;
              send_job(source, {tx * c.tile, ty * c.tile,
                                std::min(c.w, (tx + 1) * c.tile),
                                std::min(c.h, (ty + 1) * c.tile)});
              MPI_Irecv(incoming_headers[source].data(), 4, MPI_INT, source, 31,
                        MPI_COMM_WORLD, &header_requests[source]);
            } else {
              outgoing_jobs[source] = stop;
              MPI_Isend(outgoing_jobs[source].data(), 4, MPI_INT, source, 30,
                        MPI_COMM_WORLD, &job_requests[source]);
            }
          }
          MPI_Waitall(ranks, job_requests.data(), MPI_STATUSES_IGNORE);
        } else {
          while (true) {
            int job[4];
            double wait_start = wall_seconds();
            MPI_Recv(job, 4, MPI_INT, 0, 30, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            worker_idle += wall_seconds() - wait_start;
            if (job[0] < 0)
              break;
            double tile_time = 0;
            auto tile =
                render(s, c, cam, job[0], job[1], job[2], job[3], tile_time);
            render_seconds += tile_time;
            MPI_Request requests[2];
            double send_start = wall_seconds();
            MPI_Isend(job, 4, MPI_INT, 0, 31, MPI_COMM_WORLD, &requests[0]);
            MPI_Isend(tile.data(), int(tile.size()), MPI_UNSIGNED_CHAR, 0, 32,
                      MPI_COMM_WORLD, &requests[1]);
            MPI_Waitall(2, requests, MPI_STATUSES_IGNORE);
            comm += wall_seconds() - send_start;
          }
        }
      }
#endif
    } else {
      auto rendered = render(s, c, cam, 0, 0, c.w, c.h, render_seconds);
      image.swap(rendered);
    }
    double phase_seconds = wall_seconds() - phase_start;
    vector<double> rank_metrics;
#ifdef RT_HAS_MPI
    double local_metrics[4] = {render_seconds, comm, worker_idle,
                               dispatcher_wait};
    if (rank == 0)
      rank_metrics.resize(size_t(ranks) * 4);
    MPI_Gather(local_metrics, 4, MPI_DOUBLE,
               rank == 0 ? rank_metrics.data() : nullptr, 4, MPI_DOUBLE, 0,
               MPI_COMM_WORLD);
#endif
    if (rank == 0 && rank_metrics.empty())
      rank_metrics = {render_seconds, comm, worker_idle, dispatcher_wait};
    if (rank == 0 && !rank_metrics.empty() &&
        (c.mode == "static" || c.mode == "hybrid")) {
      render_seconds = 0;
      for (int r = 0; r < ranks; r++)
        render_seconds = std::max(render_seconds, rank_metrics[size_t(r) * 4]);
    }
    if (rank == 0) {
      double ws = wall_seconds();
      write_ppm(c.out, c.w, c.h, image);
      double write = wall_seconds() - ws;
      double max_render = render_seconds, max_comm = comm;
      double max_worker_idle = worker_idle,
             max_dispatcher_wait = dispatcher_wait;
      for (int r = 0; r < ranks; r++) {
        max_render = std::max(max_render, rank_metrics[size_t(r) * 4]);
        max_comm = std::max(max_comm, rank_metrics[size_t(r) * 4 + 1]);
        max_worker_idle =
            std::max(max_worker_idle, rank_metrics[size_t(r) * 4 + 2]);
        max_dispatcher_wait =
            std::max(max_dispatcher_wait, rank_metrics[size_t(r) * 4 + 3]);
      }
      int compute_ranks = 1;
      if (c.mode == "static" && ranks > 1)
        compute_ranks = ranks;
      else if (c.mode == "hybrid" && ranks > 1) {
        int tile_columns = (c.w + c.tile - 1) / c.tile;
        int tile_rows = (c.h + c.tile - 1) / c.tile;
        compute_ranks = std::min(ranks - 1, tile_columns * tile_rows);
      }
      std::cout << std::fixed << std::setprecision(6) << "mode=" << c.mode
                << " scene=" << c.scene << " ranks=" << ranks
                << " compute_ranks=" << compute_ranks
                << " threads=" << c.threads << " resolution=" << c.w << "x"
                << c.h << " spp=" << c.spp << " fov=" << c.fov
                << " scene_init=" << scene_seconds
                << " bvh_init=" << bvh_seconds << " phase=" << phase_seconds
                << " render=" << max_render << " communication=" << max_comm
                << " worker_idle=" << max_worker_idle
                << " dispatcher_wait=" << max_dispatcher_wait
                << " write=" << write << " primitives=" << s.p.size() << "\n";
      if (!c.csv.empty()) {
        std::ofstream f(c.csv, std::ios::app);
        if (!f)
          throw std::runtime_error("cannot open CSV output: " + c.csv);
        f << c.mode << ',' << c.scene << ',' << ranks << ',' << compute_ranks
          << ',' << c.threads << ',' << c.w << ',' << c.h << ',' << c.spp << ','
          << scene_seconds << ',' << bvh_seconds << ',' << phase_seconds << ','
          << max_render << ',' << max_comm << ',' << max_worker_idle << ','
          << max_dispatcher_wait << ',' << write << ',' << s.p.size() << '\n';
      }
      if (!c.metrics.empty()) {
        std::ofstream f(c.metrics);
        if (!f)
          throw std::runtime_error("cannot open metrics output: " + c.metrics);
        f << "rank,render_seconds,communication_seconds,worker_idle_seconds,"
             "dispatcher_wait_seconds\n";
        for (int r = 0; r < ranks; r++)
          f << r << ',' << rank_metrics[size_t(r) * 4] << ','
            << rank_metrics[size_t(r) * 4 + 1] << ','
            << rank_metrics[size_t(r) * 4 + 2] << ','
            << rank_metrics[size_t(r) * 4 + 3] << '\n';
      }
    }
#ifdef RT_HAS_MPI
    MPI_Finalize();
#endif
    return 0;
  } catch (std::exception const &e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 2;
  }
}
