// Checks the C interface of the es-core base moved to Rust (es_rust_core_socle.h): log, watchers,
// resources, renderer and ImageIO. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_core_socle.h"

#include <cstdio>
#include <string>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, const char* file, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", file, line, expression);
			++failures;
		}
	}

#define CHECK(x) check((x), #x, __FILE__, __LINE__)

	EsText text(const std::string& value)
	{
		return { reinterpret_cast<const uint8_t*>(value.data()), value.size() };
	}

	void append(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	void testLog()
	{
		CHECK(es_core_log_level(true, text("off")) == 3);
		CHECK(es_core_log_level(false, text("warning")) == 1);
		CHECK(es_core_log_level(false, text("")) == 0);
		CHECK(es_core_log_level(false, text("off")) == -1);

		const EsCoreLogDateTime time = { 2026, 12, 31, 7, 5, 9 };
		std::string prefix;
		es_core_log_prefix(time, 42, 1, &prefix, append);
		CHECK(prefix == "2026-12-31 07:05:09\t[42]\tWARNING\t");

		std::string elapsed;
		es_core_log_elapsed(text("Loading"), 12, &elapsed, append);
		CHECK(elapsed == "Loading 12ms");

		EsCoreLogRotation* plan = es_core_log_rotation_new(text("/logs"), 4);
		std::string path;
		es_core_log_rotation_log_path(plan, &path, append);
		CHECK(path == "/logs/es_log.txt");
		std::string removed;
		es_core_log_rotation_remove_path(plan, &removed, append);
		CHECK(removed == "/logs/es_log.3.txt");
		CHECK(es_core_log_rotation_rename_count(plan) == 4);
		const char* froms[4] = { "/logs/es_log.2.txt", "/logs/es_log.1.txt", "/logs/es_log.0.txt", "/logs/es_log.txt" };
		const char* tos[4] = { "/logs/es_log.3.txt", "/logs/es_log.2.txt", "/logs/es_log.1.txt", "/logs/es_log.0.txt" };
		for (size_t i = 0; i < 4; ++i)
		{
			std::string from;
			std::string to;
			CHECK(es_core_log_rotation_rename(plan, i, &from, append, &to, append));
			CHECK(from == froms[i] && to == tos[i]);
		}
		es_core_log_rotation_free(plan);

		EsCoreLogState* state = es_core_log_state_new();
		es_core_log_state_enqueue(state, 2, reinterpret_cast<const uint8_t*>("before"), 6);
		CHECK(es_core_log_state_needs_work(state));
		es_core_log_state_open(state, 3, true);
		CHECK(es_core_log_state_is_enabled(state));
		CHECK(es_core_log_state_level(state) == 3);
		es_core_log_state_enqueue(state, 1, reinterpret_cast<const uint8_t*>("warn"), 4);
		EsCoreLogBatch* batch = es_core_log_state_take_batch(state);
		CHECK(es_core_log_batch_count(batch) == 2);
		size_t length = 0;
		bool toStderr = false;
		const uint8_t* line = es_core_log_batch_line(batch, 0, &length, &toStderr);
		CHECK(line != nullptr && std::string(reinterpret_cast<const char*>(line), length) == "before" && toStderr);
		line = es_core_log_batch_line(batch, 1, &length, &toStderr);
		CHECK(line != nullptr && std::string(reinterpret_cast<const char*>(line), length) == "warn" && toStderr);
		CHECK(es_core_log_batch_line(batch, 2, &length, &toStderr) == nullptr);
		es_core_log_batch_free(batch);

		CHECK(es_core_log_state_disable(state));
		CHECK(!es_core_log_state_disable(state));
		es_core_log_state_set_emergency(state, true);
		CHECK(es_core_log_state_emergency(state));
		CHECK(es_core_log_state_take_emergency(state));
		CHECK(!es_core_log_state_take_emergency(state));
		es_core_log_state_open(state, 2, false);
		CHECK(!es_core_log_state_count_batch(state));
		for (int i = 0; i < 6; ++i)
			CHECK(!es_core_log_state_count_batch(state));
		CHECK(es_core_log_state_count_batch(state));
		es_core_log_state_free(state);
	}

	struct WatchHost
	{
		int ids[3];
		bool enabled[3];
		int update[3];
		bool check[3];
		bool running;
		int checked[8];
		int checkedCount;
		int changed[8];
		int changedCount;
	};

	int indexOf(WatchHost* host, void* component)
	{
		return static_cast<int>(static_cast<int*>(component) - host->ids);
	}

	bool hostRunning(void* context)
	{
		return static_cast<WatchHost*>(context)->running;
	}

	bool hostEnabled(void* context, void* component)
	{
		WatchHost* host = static_cast<WatchHost*>(context);
		return host->enabled[indexOf(host, component)];
	}

	int32_t hostUpdate(void* context, void* component)
	{
		WatchHost* host = static_cast<WatchHost*>(context);
		return host->update[indexOf(host, component)];
	}

	bool hostCheck(void* context, void* component)
	{
		WatchHost* host = static_cast<WatchHost*>(context);
		const int index = indexOf(host, component);
		host->checked[host->checkedCount++] = index;
		return host->check[index];
	}

	void hostChanged(void* context, void* component)
	{
		WatchHost* host = static_cast<WatchHost*>(context);
		host->changed[host->changedCount++] = indexOf(host, component);
	}

	void testWatchers()
	{
		const EsCoreBatteryInfo none = { false, 0, false };
		const EsCoreBatteryInfo charging = { true, 80, true };
		const EsCoreBatteryInfo lower = { true, 79, true };
		CHECK(!es_core_battery_changed(&none, &none));
		CHECK(es_core_battery_changed(&none, &charging));
		CHECK(!es_core_battery_changed(&charging, &charging));
		CHECK(es_core_battery_changed(&charging, &lower));

		EsCoreNetworkWatcher* network = es_core_network_watcher_new(true);
		EsCoreNetworkState networkState = {};
		CHECK(!es_core_network_watcher_update(network, text(""), false, &networkState));
		CHECK(!networkState.isConnected && !networkState.isPlaneMode);
		CHECK(es_core_network_watcher_update(network, text("192.168.1.2"), false, &networkState));
		CHECK(networkState.isConnected && !networkState.isPlaneMode);
		CHECK(!es_core_network_watcher_update(network, text("192.168.1.2"), false, &networkState));
		CHECK(es_core_network_watcher_update(network, text("192.168.1.2"), true, &networkState));
		CHECK(networkState.isPlaneMode);
		CHECK(es_core_network_watcher_update(network, text("192.168.1.2"), false, &networkState));
		CHECK(!networkState.isPlaneMode);
		es_core_network_watcher_free(network);

		EsCoreNetworkWatcher* noPlane = es_core_network_watcher_new(false);
		CHECK(es_core_network_watcher_update(noPlane, text("10.0.0.1"), true, &networkState));
		CHECK(networkState.isConnected && !networkState.isPlaneMode);
		es_core_network_watcher_free(noPlane);

		EsCoreWatchers* watchers = es_core_watchers_new();
		WatchHost host = {};
		host.enabled[0] = true;
		host.enabled[1] = false;
		host.enabled[2] = true;
		host.update[0] = 500;
		host.update[1] = 500;
		host.update[2] = 2000;
		host.check[0] = true;
		host.check[1] = true;
		host.check[2] = false;
		host.running = true;
		CHECK(!es_core_watchers_is_running(watchers));
		es_core_watchers_set_running(watchers, true);
		CHECK(es_core_watchers_is_running(watchers));
		es_core_watchers_register(watchers, &host.ids[0], 0, 1000);
		es_core_watchers_register(watchers, &host.ids[1], 0, 1000);
		es_core_watchers_register(watchers, &host.ids[2], 0, 1000);
		CHECK(es_core_watchers_component_count(watchers) == 3);
		CHECK(es_core_watchers_component_at(watchers, 1) == &host.ids[1]);
		const EsCoreWatchersHost callbacks = { &host, hostRunning, hostEnabled, hostUpdate, hostCheck, hostChanged };
		es_core_watchers_run_round(watchers, &callbacks, 1000000000LL);
		CHECK(host.checkedCount == 2 && host.checked[0] == 0 && host.checked[1] == 2);
		CHECK(host.changedCount == 1 && host.changed[0] == 0);

		host.enabled[1] = true;
		es_core_watchers_run_round(watchers, &callbacks, 1500000000LL);
		CHECK(host.checkedCount == 4 && host.checked[2] == 0 && host.checked[3] == 1);
		es_core_watchers_reset(watchers, &host.ids[1], 1500000000LL);
		es_core_watchers_run_round(watchers, &callbacks, 1500000000LL);
		CHECK(host.checkedCount == 5 && host.checked[4] == 1);
		host.running = false;
		es_core_watchers_run_round(watchers, &callbacks, 9000000000LL);
		CHECK(host.checkedCount == 5);

		es_core_watchers_add_notification(watchers, &host.ids[0]);
		es_core_watchers_add_notification(watchers, &host.ids[1]);
		CHECK(es_core_watchers_notification_count(watchers) == 2);
		CHECK(es_core_watchers_notification_at(watchers, 0) == &host.ids[0]);
		es_core_watchers_remove_notification(watchers, &host.ids[0]);
		CHECK(es_core_watchers_notification_count(watchers) == 1);
		CHECK(es_core_watchers_notification_at(watchers, 0) == &host.ids[1]);
		es_core_watchers_set_paused(watchers, true);
		CHECK(es_core_watchers_is_paused(watchers));
		es_core_watchers_set_paused(watchers, false);
		es_core_watchers_clear_components(watchers);
		CHECK(es_core_watchers_component_count(watchers) == 0);
		es_core_watchers_free(watchers);
	}

	void testResources()
	{
		EsCoreFontChoice choice = {};
		std::string path;
		es_core_font_choice(30, 1.5f, text("/fonts/a.ttf"), text(":/default.ttf"), &choice, &path, append);
		CHECK(choice.size == 45 && choice.drawn == 45 && path == "/fonts/a.ttf");
		path.clear();
		es_core_font_choice(30, 0.0f, text(""), text(":/default.ttf"), &choice, &path, append);
		CHECK(choice.size == 0 && choice.drawn == 30 && path == ":/default.ttf");

		const std::string defaultFont = ":/default.ttf";
		const std::string themeFont = "/theme/font.ttf";
		const std::string oldFont = "/old/font.ttf";
		const uint32_t bothFlags = 32 | 64;
		int32_t size = 0;
		path.clear();
		CHECK(es_core_theme_font(false, 0, EsText{}, bothFlags, false, 0.0f, false, EsText{}, text(defaultFont), 1920, 1080, &size, &path, append));
		CHECK(size == 48 && path == ":/default.ttf");
		path.clear();
		CHECK(es_core_theme_font(false, 0, EsText{}, bothFlags, true, 0.1f, true, text(themeFont), text(defaultFont), 1920, 1080, &size, &path, append));
		CHECK(size == 108 && path == "/theme/font.ttf");
		path.clear();
		CHECK(es_core_theme_font(true, 33, text(oldFont), bothFlags, false, 0.0f, false, EsText{}, text(defaultFont), 1920, 1080, &size, &path, append));
		CHECK(size == 33 && path == "/old/font.ttf");
		CHECK(!es_core_theme_font(false, 0, EsText{}, 0, false, 0.0f, false, EsText{}, text(defaultFont), 1920, 1080, &size, &path, append));

		EsCoreTextureOptions options = es_core_texture_options(false, text("/pic.png"), false, true);
		CHECK(options.isKept && options.isReadLater);
		options = es_core_texture_options(true, text(":/pic.png"), true, true);
		CHECK(options.isKept && !options.isReadLater);
		options = es_core_texture_options(true, text("/pic.png"), false, false);
		CHECK(!options.isKept && !options.isReadLater);
	}

	void testRenderers()
	{
		CHECK(es_core_screen_proportion(5, 0) == 1.0f);
		CHECK(es_core_screen_is_vertical(100, 200));
		CHECK(!es_core_screen_is_vertical(200, 100));
		CHECK(es_core_screen_is_small(text(""), 480, 1080));
		CHECK(!es_core_screen_is_small(text("false"), 320, 240));
		CHECK(es_core_screen_fullscreen_menus(text("true"), text(""), 1920, 1080));
		CHECK(!es_core_screen_fullscreen_menus(text("false"), text(""), 320, 240));

		EsCoreScreenResize resize = {};
		CHECK(!es_core_screen_resize(800, 600, 800, 600, 0, 0, 0, 0, 0, &resize));
		CHECK(es_core_screen_resize(800, 600, 1024, 768, 640, 480, 5, 6, 1, &resize));
		CHECK(resize.window_width == 1024 && resize.window_height == 768 && resize.width == 480 && resize.height == 640 && resize.offset_x == 5 && resize.offset_y == 6);
		CHECK(es_core_screen_margin_changed(1, 2, 1, 3));
		CHECK(!es_core_screen_margin_changed(1, 2, 1, 2));

		CHECK(es_core_window_mode(true, true) == EsCoreWindowMode::Windowed);
		CHECK(es_core_window_mode(false, true) == EsCoreWindowMode::FullscreenBorderless);
		CHECK(es_core_window_mode(false, false) == EsCoreWindowMode::Fullscreen);
		int32_t width = 0;
		int32_t height = 0;
		CHECK(es_core_window_maximized_size(true, &width, &height) && width == 1280 && height == 720);
		CHECK(!es_core_window_maximized_size(false, &width, &height));
		CHECK(es_core_window_should_center(false, true));
		CHECK(!es_core_window_should_center(true, true));
		CHECK(es_core_window_apply_real_size(false, true, 1920, 1080, 1280, 720));
		CHECK(!es_core_window_apply_real_size(true, true, 1920, 1080, 1280, 720));
		CHECK(es_core_window_restore_position(true, 1280, 720));
		CHECK(!es_core_window_restore_position(true, 0, 720));
		CHECK(es_core_window_reset_position(true, true, 1920, 1080, 1920, 1080));
		CHECK(!es_core_window_reset_position(true, false, 1920, 1080, 0, 0));

		const EsCoreGlVersion first = es_core_gl_first_version(true);
		CHECK(first.major == 3 && first.minor == 2);
		const EsCoreGlVersion desktop = es_core_gl_first_version(false);
		CHECK(desktop.major == 3 && desktop.minor == 3);
		EsCoreGlVersion next = {};
		CHECK(es_core_gl_next_version(true, first, &next) && next.major == 3 && next.minor == 1);
		EsCoreGlVersion last = {};
		CHECK(es_core_gl_next_version(true, next, &last) && last.major == 3 && last.minor == 0);
		CHECK(!es_core_gl_next_version(true, last, &next));
		CHECK(!es_core_gl_next_version(false, first, &next));
		CHECK(es_core_gl_version_supported(true, 3, 0, true));
		CHECK(!es_core_gl_version_supported(true, 3, 0, false));
		CHECK(es_core_gl_version_supported(false, 3, 3, true));
		CHECK(!es_core_gl_version_supported(false, 3, 2, true));

		std::string driver;
		es_core_gl_driver_name(true, &driver, append);
		CHECK(driver == "OPENGL ES 3.0");
		driver.clear();
		es_core_gl_driver_name(false, &driver, append);
		CHECK(driver == "OPENGL 3.3");

		std::string message;
		es_core_gl_downgrade_message({ 3, 2 }, { 3, 1 }, text("not available"), &message, append);
		CHECK(message == "OpenGL ES 3.2 context unavailable (not available), trying 3.1");
		message.clear();
		es_core_gl_mismatch_message(false, 2, 1, &message, append);
		CHECK(message == "Requested OPENGL 3.3 but SDL created context 2.1");

		int32_t interval = 0;
		CHECK(es_core_vsync_attempt(true, 0, &interval) && interval == 1);
		CHECK(es_core_vsync_attempt(true, 1, &interval) && interval == -1);
		CHECK(!es_core_vsync_attempt(true, 2, &interval));
		CHECK(es_core_vsync_attempt(false, 0, &interval) && interval == 0);
		CHECK(es_core_renderer_uses_shader(4, true, text(":/shader.glsl")));
		CHECK(!es_core_renderer_uses_shader(4, true, text("")));
		CHECK(!es_core_renderer_uses_shader(0, true, text(":/shader.glsl")));

		CHECK(es_core_frame_take_changed());
		CHECK(!es_core_frame_take_changed());
		es_core_frame_invalidate();
		CHECK(es_core_frame_take_changed());
		CHECK(!es_core_frame_take_changed());
	}

	void testImageIO()
	{
		const uint8_t source[16] = { 0, 0, 0, 0, 255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 255 };
		uint8_t destination[4] = {};
		es_core_image_downscale_box(source, 8, 2, 2, destination, 1, 1);
		CHECK(destination[0] == 64 && destination[1] == 64 && destination[2] == 64 && destination[3] == 160);
		CHECK(es_core_image_can_resize_stb(2, 2, 8, 1, 1));
		CHECK(!es_core_image_can_resize_stb(0, 2, 8, 1, 1));
		CHECK(es_core_image_png_size_ok(10));
		CHECK(es_core_image_png_source_ok(2, 2));
		CHECK(!es_core_image_png_source_ok(0, 2));

		EsCorePngPlan plan = {};
		CHECK(es_core_image_png_plan(400, 200, true, 100.0f, 100.0f, false, 1920, 1080, &plan));
		CHECK(plan.width == 100 && plan.height == 50 && plan.resized);
		CHECK(es_core_image_png_plan(400, 200, false, 0.0f, 0.0f, false, 1920, 1080, &plan));
		CHECK(plan.width == 400 && plan.height == 200 && !plan.resized);
		CHECK(!es_core_image_png_plan(0, 200, false, 0.0f, 0.0f, false, 1920, 1080, &plan));
		CHECK(es_core_image_png_plan(400, 200, true, 0.0f, 0.0f, false, 1920, 1080, &plan));
		CHECK(plan.width == 400 && plan.height == 200 && !plan.resized);

		CHECK(es_core_image_animation_step(-1, false, 0) == EsCoreAnimationStep::NotRequested);
		CHECK(es_core_image_animation_step(0, false, 0) == EsCoreAnimationStep::RetrySingle);
		CHECK(es_core_image_animation_step(0, true, 1) == EsCoreAnimationStep::UseFrame);
		CHECK(es_core_image_animation_step(1, true, 1) == EsCoreAnimationStep::MissingFrame);
		CHECK(es_core_image_try_png_fast_path(-1));
		CHECK(!es_core_image_try_png_fast_path(0));

		EsCoreMultiBitmapPlan multi = {};
		es_core_image_multi_bitmap_plan(3, 0, &multi);
		CHECK(multi.totalFrames == 3 && multi.frameTime == 100 && multi.hasAnimation);
		es_core_image_multi_bitmap_plan(1, 500, &multi);
		CHECK(multi.totalFrames == 1 && multi.frameTime == 0 && !multi.hasAnimation);
	}
}   // namespace

int main()
{
	testLog();
	testWatchers();
	testResources();
	testRenderers();
	testImageIO();

	if (failures)
		std::fprintf(stderr, "%d check(s) failed\n", failures);
	else
		std::printf("core socle tests passed\n");
	return failures ? 1 : 0;
}
