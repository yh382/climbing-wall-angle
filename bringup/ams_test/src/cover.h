// bringup/ams_test/src/cover.h
// 按歌名、歌手去苹果音乐商店（iTunes Search API）查封面，下载、解码、做成模糊小图。
// 在自己的任务里跑，不卡画面。查不到、没网就什么也不给，画面继续用按歌名算的颜色。
#pragma once
#include <stdint.h>
#include <string>
#include "bg.h"

namespace cover {

void begin();
// 请求一首歌的封面。id 用来认领结果：只认最新请求的那个。
void request(uint32_t id, const std::string& title, const std::string& artist, const std::string& album);
// 有新结果就拷出来并返回 true。
bool take(uint32_t& id, bg::Tex& out);
// 最近一次的情况，打印用
std::string lastStatus();

}  // namespace cover
