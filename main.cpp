#include <Windows.h>

#include <chrono>
#include <thread>
#include <string>
#include <cstdint>
#include <algorithm>
#include <cwchar>

#pragma comment(lib, "winmm.lib")

// 窗口名
constexpr wchar_t WINDOW_CLASS_NAME[] = L"PlaneWarsWindow";
constexpr wchar_t WINDOW_TITLE[] = L"PlaneWars";

// 窗口大小
constexpr int WINDOW_WIDTH = 480;
constexpr int WINDOW_HEIGH = 720;

// 窗口处理函数
LRESULT CALLBACK WindowProc(
	HWND hwnd,
	UINT msg,
	WPARAM wParam,
	LPARAM lParam
)
{
	switch (msg)
	{
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	default:
		return DefWindowProcW(hwnd, msg, wParam, lParam);
	}
}

// 处理 Windows 消息队列
bool ProcessEvents(int& exitCode)
{
	MSG msg{};
	// 非阻塞拿取消息并移除
	while(PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
	{
		if (msg.message == WM_QUIT)
		{
			exitCode = static_cast<int>(msg.wParam);
			return false;
		}
		// 翻译
		TranslateMessage(&msg);
		// 转发
		DispatchMessageW(&msg);
	}
	return true;
}

// 渲染游戏画面
void Render()
{
	// TODO: 绘制游戏画面
}

// 更新游戏状态
void update(double deltaTime)
{
	(void)deltaTime;
}

// 高精度等待
bool WaitUntil(
	HANDLE timer,
	std::chrono::steady_clock::time_point deadline
)
{
	using Clock = std::chrono::steady_clock;
	using TimerTick = std::chrono::duration<
		LONGLONG,
		std::ratio<1, 10000000>>;
	constexpr auto SPIN_THREADSHOLD = std::chrono::microseconds(1000);

	const auto remaining = deadline - Clock::now();

	// 高分辨率等待
	if (remaining > SPIN_THREADSHOLD)
	{
		const auto sleepDuration = remaining - SPIN_THREADSHOLD;

		LARGE_INTEGER dueTime{};
		dueTime.QuadPart = -std::chrono::duration_cast<TimerTick>(sleepDuration).count();
		if (dueTime.QuadPart < 0)
		{
			if (!SetWaitableTimer(
				timer,
				&dueTime,
				0,
				nullptr,
				nullptr,
				FALSE))
			{
				return false;
			}

			if (WaitForSingleObject(timer, INFINITE) != WAIT_OBJECT_0)
			{
				return false;
			}

		}
	}

	while (Clock::now() < deadline)
	{
		YieldProcessor();
	}

	return true;

}

// 游戏主循环
int GameLoop(HWND hwnd)
{
	using Clock = std::chrono::steady_clock;
	using Seconds = std::chrono::duration<double>;
	using Milliseconds = std::chrono::duration<double, std::milli>;

	// 目标帧率
	constexpr double TARGET_FPS = 60.0;
	// 目标帧时
	constexpr double TARGET_FRAME_TIME = 1.0 / TARGET_FPS;
	// 目标帧时时间
	const auto targetFrameDuration = std::chrono::duration_cast<Clock::duration>(Seconds(TARGET_FRAME_TIME));

	// 创建高帧率计时器
	HANDLE timer = CreateWaitableTimerExW(
		nullptr,
		nullptr,
		CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
		TIMER_ALL_ACCESS
	);
	if (timer == nullptr)
	{
		MessageBox(
			hwnd,
			L"Faild to create high-resolution timer.",
			L"Error",
			MB_OK | MB_ICONERROR);
		return -1;
	}

	// 设置当前时间为时间基准时
	auto previousTime = Clock::now();
	auto fpsSampleTime = previousTime;
	
	// 帧计数
	std::uint64_t frameCount = 0;

	double maxFrameTime = 0.0;
	double maxEventTime = 0.0;
	double maxWorkTime = 0.0;
	double maxLateTime = 0.0;

		// 退出码
	int exitCode = 0;

	// 主循环
	while (true)
	{
		// 帧循环开始计时
		const auto frameStart = Clock::now();

		// 计算帧时间间隔
		const double deltaTime = Seconds(frameStart - previousTime).count();

		// 步进时间
		previousTime = frameStart;

		// 处理操作系统消息
		if (!ProcessEvents(exitCode)) break;

		const auto eventEnd = Clock::now();

		// 更新游戏状态
		update(deltaTime);

		// 渲染画面
		Render();

		const auto workEnd = Clock::now();

		// 计算本帧目标结束时间
		const auto deadline = frameStart + targetFrameDuration;

		// 高精度帧率限制
		if (!WaitUntil(timer, deadline))
		{
			exitCode = -1;
			break;
		}

		const auto frameEnd = Clock::now();

		// 性能统计
		maxFrameTime = (std::max)(maxFrameTime, deltaTime * 1000.0);

		maxEventTime = (std::max)(maxEventTime, Milliseconds(eventEnd - frameStart).count());

		maxWorkTime = (std::max)(maxWorkTime, Milliseconds(workEnd - frameStart).count());

		maxLateTime = (std::max)(maxLateTime, Milliseconds(frameEnd - deadline).count());


		// FPS 统计
		++frameCount;
		// 刷新窗口标题/s
		const double elapsed = Seconds(Clock::now() - fpsSampleTime).count();
		if (elapsed >= 1.0)
		{
			const double fps = frameCount / elapsed;
			const double frameTime = 1000 * elapsed / frameCount;
			wchar_t title[256]{};
			swprintf_s(
				title,
				256,
				L"Ace of Aces | FPS: %.1f | "
				L"Frame: %.2f ms | Max: %.2f ms | "
				L"Event: %.2f ms | Work: %.2f ms | "
				L"Late: %.2f ms",
				fps,
				frameTime,
				maxFrameTime,
				maxEventTime,
				maxWorkTime,
				maxLateTime
			);
			SetWindowTextW(hwnd, title);
			// 重置统计计数器
			frameCount = 0;
			fpsSampleTime = frameEnd;
			maxFrameTime = 0.0;
			maxEventTime = 0.0;
			maxWorkTime = 0.0;
			maxLateTime = 0.0;
		}
	}
	// 释放定时器资源
	CloseHandle(timer);
	return exitCode;
}

int WINAPI wWinMain(
	// 当前可执行模块的实例句柄
	_In_ HINSTANCE hInstance,
	// 历史兼容参数
	_In_opt_ HINSTANCE hPrevInstance,
	// Unicode 命令行参数
	_In_ LPWSTR lpCmdLine,
	// 初始窗口显示方式
	_In_ int nCmdShow
)
{
	// 窗口类
	WNDCLASSW wc{};
	wc.lpfnWndProc = WindowProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = WINDOW_CLASS_NAME;
	wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));

	// 注册窗口类
	if (!RegisterClassW(&wc)) return -1;

	// 创建窗口
	HWND hwnd = CreateWindowExW(
		0,
		WINDOW_CLASS_NAME,
		WINDOW_TITLE,
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		WINDOW_WIDTH,
		WINDOW_HEIGH,
		nullptr,
		nullptr,
		hInstance,
		nullptr
	);

	if (hwnd == nullptr) return -1;

	// 显示窗口
	ShowWindow(hwnd, nCmdShow);

	// 游戏主循环
	return GameLoop(hwnd);

}