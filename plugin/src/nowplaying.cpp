// 再生中の曲を Windows のメディア情報（SMTC）から読む。
// 2 秒ごとに読み、曲かジャケットが変わったら state を差し替える。
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>

#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>

#include <obs-module.h>
#include <plugin-support.h>

#include "nowplaying.h"

using namespace winrt::Windows::Media::Control;
using namespace winrt::Windows::Storage::Streams;

static std::atomic<bool> running;
static std::thread worker;
static std::mutex mu;
static NowPlaying state;

NowPlaying nowplaying_get()
{
	std::lock_guard<std::mutex> g(mu);
	return state;
}

static std::string utf8(winrt::hstring const &w)
{
	if (w.empty())
		return {};
	int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
	std::string s(n, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
	return s;
}

static void loop()
{
	winrt::init_apartment();
	GlobalSystemMediaTransportControlsSessionManager mgr{nullptr};
	for (; running; std::this_thread::sleep_for(std::chrono::seconds(2))) {
		// 失敗はこの回だけ飛ばして、次の回にやり直す（曲を読んでいる最中にブラウザを閉じたときなど）
		try {
			if (!mgr)
				mgr = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
			// ponytail: 「現在のセッション」1つだけ見る。複数アプリが鳴るとき YouTube Music を選ぶ処理は未実装
			NowPlaying n;
			if (auto s = mgr.GetCurrentSession()) {
				auto p = s.TryGetMediaPropertiesAsync().get();
				n.title = utf8(p.Title());
				n.artist = utf8(p.Artist());
				n.playing = s.GetPlaybackInfo().PlaybackStatus() ==
					    GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
				// ジャケットは曲名より遅れて差し替わることがあるので、曲名が同じでも毎回読む
				if (auto t = p.Thumbnail(); t && n.playing) {
					auto st = t.OpenReadAsync().get();
					Buffer buf((uint32_t)st.Size());
					auto r = st.ReadAsync(buf, buf.Capacity(), InputStreamOptions::None).get();
					n.thumb.assign(r.data(), r.data() + r.Length());
				}
			}
			// state を書くのはこのスレッドだけなので、読むだけならロックは要らない
			if (state.version && n.playing == state.playing &&
			    (!n.playing || (n.title == state.title && n.artist == state.artist && n.thumb == state.thumb)))
				continue;
			obs_log(LOG_INFO, "now playing: %s (ジャケット %zu バイト)",
				n.playing ? (n.title + " / " + n.artist).c_str() : "(再生なし)", n.thumb.size());
			std::lock_guard<std::mutex> g(mu);
			n.version = state.version + 1;
			state = n;
		} catch (winrt::hresult_error const &e) {
			obs_log(LOG_WARNING, "now playing: 失敗 0x%08x", (unsigned)e.code().value);
		}
	}
}

void nowplaying_start()
{
	running = true;
	worker = std::thread(loop);
}

void nowplaying_stop()
{
	running = false;
	if (worker.joinable())
		worker.join();
}
