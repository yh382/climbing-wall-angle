// bringup/ams_test/src/cover.cpp
#include "cover.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <mutex>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "jpeg_decoder.h"
#include "cJSON.h"
#include "match.h"

namespace cover {

struct Req {
  uint32_t id = 0;
  std::string title, artist, album;
};

static std::mutex m;
static Req pending;          // 最新的请求（旧的直接被覆盖）
static bool hasPending = false;
static bool hasResult = false;
static uint32_t resultId = 0;
static bg::Tex* result = nullptr;   // 小图 12 KB，放 PSRAM
static std::string status = "还没查过";

// 小缓存：最近查过的 12 首，省得重复上网
struct CacheEntry {
  std::string key;
  bool found = false;
  bg::Tex tex;
};
static CacheEntry* cache = nullptr;
static const int CACHE_N = 12;
static int cacheNext = 0;

static void setStatus(const std::string& s) {
  std::lock_guard<std::mutex> lk(m);
  status = s;
}

static std::string urlEncode(const std::string& s) {
  static const char* hex = "0123456789ABCDEF";
  std::string o;
  for (unsigned char c : s) {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
      o += (char)c;
    } else {
      o += '%';
      o += hex[c >> 4];
      o += hex[c & 15];
    }
  }
  return o;
}

// HTTPS GET，正文最多 maxLen 字节。返回 HTTP 状态码（失败 <0）。
static int httpGet(const std::string& url, std::string& body, size_t maxLen) {
  body.clear();
  esp_http_client_config_t cfg = {};
  cfg.url = url.c_str();
  cfg.timeout_ms = 12000;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.buffer_size = 2048;
  cfg.buffer_size_tx = 1024;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (!c) return -1;
  int code = -2;
  if (esp_http_client_open(c, 0) == ESP_OK) {
    esp_http_client_fetch_headers(c);
    code = esp_http_client_get_status_code(c);
    char buf[1024];
    int n;
    while ((n = esp_http_client_read(c, buf, sizeof(buf))) > 0) {
      body.append(buf, n);
      if (body.size() > maxLen) { code = -3; break; }
    }
    esp_http_client_close(c);
  }
  esp_http_client_cleanup(c);
  return code;
}

// 把搜索结果 JSON 拆成候选列表
static void parseResults(const std::string& json, std::vector<match::Cand>& out) {
  out.clear();
  cJSON* root = cJSON_ParseWithLength(json.data(), json.size());
  if (!root) return;
  cJSON* arr = cJSON_GetObjectItem(root, "results");
  cJSON* it;
  cJSON_ArrayForEach(it, arr) {
    match::Cand c;
    cJSON* v;
    if ((v = cJSON_GetObjectItem(it, "trackName")) && cJSON_IsString(v)) c.title = v->valuestring;
    if ((v = cJSON_GetObjectItem(it, "artistName")) && cJSON_IsString(v)) c.artist = v->valuestring;
    if ((v = cJSON_GetObjectItem(it, "collectionName")) && cJSON_IsString(v)) c.album = v->valuestring;
    if ((v = cJSON_GetObjectItem(it, "artworkUrl100")) && cJSON_IsString(v)) c.art = v->valuestring;
    if (c.art.rfind("https://", 0) == 0) out.push_back(c);
  }
  cJSON_Delete(root);
}

static bool search(const std::string& entity, const std::string& store, const std::string& term,
                   std::vector<match::Cand>& out, std::string& why) {
  std::string url = "https://itunes.apple.com/search?entity=" + entity + "&limit=15&country=" + store + "&term=" + urlEncode(term);
  std::string json;
  int code = httpGet(url, json, 160 * 1024);
  if (code != 200) { why = "搜索失败 HTTP " + std::to_string(code); return false; }
  parseResults(json, out);
  return true;
}

static bool lookup(const Req& r, bg::Tex& out, std::string& why) {
  // 香港区中文最全（简体歌名也能搜到），找不到再试美国区。
  // 先按“歌名 歌手”搜，挑专辑、歌名、歌手都对得上的；专辑对不上就按“专辑 歌手”再搜一次专辑。
  std::string art, picked;
  int bestAlbum = -1;
  why = "商店里没找到对得上的";
  for (const char* st : {"hk", "us"}) {
    std::vector<match::Cand> cs;
    for (const std::string& t : {r.title, match::base(r.title)}) {
      if (!search("song", st, t + " " + r.artist, cs, why)) continue;
      int al = 0;
      int i = match::pick(cs, r.title, r.artist, r.album, false, &al);
      if (i >= 0 && al > bestAlbum) {
        bestAlbum = al; art = cs[i].art;
        picked = cs[i].title + " / " + cs[i].artist + " / " + cs[i].album + "（" + st + "区）";
      }
      if (bestAlbum >= 2 || r.album.empty()) break;
      if (t == match::base(r.title)) break;
    }
    if (bestAlbum < 2 && !r.album.empty() && search("album", st, r.album + " " + r.artist, cs, why)) {
      int al = 0;
      int i = match::pick(cs, "", r.artist, r.album, true, &al);
      if (i >= 0 && al > bestAlbum) {
        bestAlbum = al; art = cs[i].art;
        picked = "专辑 " + cs[i].album + " / " + cs[i].artist + "（" + st + "区）";
      }
    }
    if (bestAlbum >= 2 || (!art.empty() && r.album.empty())) break;
  }
  if (art.empty()) return false;
  why = "找到 " + picked + (bestAlbum >= 2 || r.album.empty() ? "" : "，专辑没对上");
  std::string jpg;
  int code = httpGet(art, jpg, 200 * 1024);
  if (code != 200 || jpg.empty()) { why = "下载封面失败 HTTP " + std::to_string(code); return false; }
  const int maxW = 200, maxH = 200;
  uint8_t* rgb = (uint8_t*)heap_caps_malloc(maxW * maxH * 3, MALLOC_CAP_SPIRAM);
  if (!rgb) { why = "内存不够"; return false; }
  esp_jpeg_image_cfg_t jc = {};
  jc.indata = (uint8_t*)jpg.data();
  jc.indata_size = jpg.size();
  jc.outbuf = rgb;
  jc.outbuf_size = maxW * maxH * 3;
  jc.out_format = JPEG_IMAGE_FORMAT_RGB888;
  jc.out_scale = JPEG_IMAGE_SCALE_0;
  esp_jpeg_image_output_t info = {};
  esp_err_t e = esp_jpeg_decode(&jc, &info);
  if (e != ESP_OK || info.width == 0 || info.height == 0) {
    heap_caps_free(rgb);
    why = "封面解码失败";
    return false;
  }
  bg::fromRGB888(out, rgb, info.width, info.height);
  heap_caps_free(rgb);
  why += "，封面 " + std::to_string(info.width) + "×" + std::to_string(info.height);
  return true;
}

static void task(void*) {
  for (;;) {
    Req r;
    {
      std::lock_guard<std::mutex> lk(m);
      if (hasPending) { r = pending; hasPending = false; }
    }
    if (!r.id) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }

    std::string key = r.title + "\n" + r.artist + "\n" + r.album;
    int hit = -1;
    for (int i = 0; i < CACHE_N; ++i)
      if (!cache[i].key.empty() && cache[i].key == key) hit = i;
    if (hit >= 0) {
      if (cache[hit].found) {
        std::lock_guard<std::mutex> lk(m);
        *result = cache[hit].tex; resultId = r.id; hasResult = true;
      }
      setStatus(cache[hit].found ? "缓存里有" : "缓存：上次没找到");
      continue;
    }
    if (WiFi.status() != WL_CONNECTED) {
      // 还没连上（比如刚开机）：把请求放回去，等连上再查；期间有新请求就用新的
      setStatus("等 Wi‑Fi 连上再查封面");
      {
        std::lock_guard<std::mutex> lk(m);
        if (!hasPending) { pending = r; hasPending = true; }
      }
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }

    uint32_t t0 = millis();
    std::string why;
    static bg::Tex* texp = (bg::Tex*)heap_caps_malloc(sizeof(bg::Tex), MALLOC_CAP_SPIRAM);
    bg::Tex& tex = *texp;
    bool ok = lookup(r, tex, why);
    CacheEntry& ce = cache[cacheNext];
    cacheNext = (cacheNext + 1) % CACHE_N;
    ce.key = key; ce.found = ok;
    if (ok) ce.tex = tex;
    setStatus(why + "，用时 " + std::to_string(millis() - t0) + " ms");
    if (ok) {
      std::lock_guard<std::mutex> lk(m);
      *result = tex; resultId = r.id; hasResult = true;
    }
  }
}

void begin() {
  result = (bg::Tex*)heap_caps_malloc(sizeof(bg::Tex), MALLOC_CAP_SPIRAM);
  cache = (CacheEntry*)heap_caps_malloc(sizeof(CacheEntry) * CACHE_N, MALLOC_CAP_SPIRAM);
  for (int i = 0; i < CACHE_N; ++i) new (&cache[i]) CacheEntry();
  xTaskCreatePinnedToCore(task, "cover", 12288, nullptr, 3, nullptr, 0);
}

void request(uint32_t id, const std::string& title, const std::string& artist, const std::string& album) {
  std::lock_guard<std::mutex> lk(m);
  pending.id = id; pending.title = title; pending.artist = artist; pending.album = album;
  hasPending = true;
}

bool take(uint32_t& id, bg::Tex& out) {
  std::lock_guard<std::mutex> lk(m);
  if (!hasResult) return false;
  id = resultId;
  out = *result;
  hasResult = false;
  return true;
}

std::string lastStatus() {
  std::lock_guard<std::mutex> lk(m);
  return status;
}

}  // namespace cover
