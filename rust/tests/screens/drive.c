// Loaded before SDL (LD_PRELOAD), plays a script in EmulationStation and writes what is on the screen, without any
// change to its code. The clock only moves with the frames, so that two runs draw the same thing. See screens.py.
//
// SCREENS_SCRIPT: steps separated by ";"   wait <frames>   key <name of SDL>   down <name>   up <name>   text <text>   shot <name>   quit
// SCREENS_OUT: the folder of the pictures
// SCREENS_SLEEP: if it is set, ES can wait and sleep (screensaver, power saver)

#define _GNU_SOURCE
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3_image/SDL_image.h>

#include <dlfcn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define FRAME_MS 16
#define START 1767268800   // 2026-01-01 12:00 UTC

static atomic_ullong ticks = 1000;
static char* script;
static int waiting;
static SDL_Event events[64];
static int firstEvent, eventCount;

static void* next(const char* name)
{
	void* function = dlsym(RTLD_NEXT, name);
	if (function == NULL)
	{
		fprintf(stderr, "screens: %s is missing\n", name);
		_exit(3);
	}
	return function;
}

Uint64 SDL_GetTicks(void)
{
	return atomic_load(&ticks);
}

time_t time(time_t* result)
{
	const time_t now = START + (time_t)(atomic_load(&ticks) / 1000);
	if (result != NULL)
		*result = now;
	return now;
}

static void push(SDL_Event event)
{
	if (eventCount < 64)
		events[(firstEvent + eventCount++) % 64] = event;
}

bool SDL_PollEvent(SDL_Event* event)
{
	if (event != NULL && eventCount > 0)
	{
		*event = events[firstEvent];
		firstEvent = (firstEvent + 1) % 64;
		--eventCount;
		return true;
	}
	static bool (*poll)(SDL_Event*);
	if (poll == NULL)
		poll = next("SDL_PollEvent");
	return poll(event);
}

static void pushKey(const char* name, bool isDown)
{
	SDL_Event event;
	SDL_zero(event);
	event.type = isDown ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
	event.key.timestamp = SDL_MS_TO_NS(atomic_load(&ticks));
	event.key.key = SDL_GetKeyFromName(name);
	event.key.down = isDown;
	if (event.key.key == SDLK_UNKNOWN)
	{
		fprintf(stderr, "screens: unknown key %s\n", name);
		_exit(3);
	}
	push(event);
}

static void shoot(SDL_Window* window, const char* name)
{
	int width, height;
	SDL_GetWindowSizeInPixels(window, &width, &height);
	void(APIENTRY * readPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) = (void*)SDL_GL_GetProcAddress("glReadPixels");
	SDL_Surface* picture = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
	readPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, picture->pixels);
	for (int i = 3; i < picture->pitch * height; i += 4)
		((unsigned char*)picture->pixels)[i] = 255;   // the screen has no transparency
	SDL_FlipSurface(picture, SDL_FLIP_VERTICAL);

	char path[4096];
	snprintf(path, sizeof(path), "%s/%s.png", getenv("SCREENS_OUT"), name);
	if (!IMG_SavePNG(picture, path))
	{
		fprintf(stderr, "screens: cannot write %s: %s\n", path, SDL_GetError());
		_exit(3);
	}
	SDL_DestroySurface(picture);
}

// The steps up to the next wait
static void play(SDL_Window* window)
{
	while (waiting == 0 && script != NULL && *script != 0)
	{
		char* step = strsep(&script, ";");
		step += strspn(step, " \n");
		char* value = strchr(step, ' ');
		value = value != NULL ? value + 1 : step + strlen(step);
		if (strncmp(step, "wait ", 5) == 0)
			waiting = atoi(value);
		else if (strncmp(step, "key ", 4) == 0)
		{
			pushKey(value, true);
			pushKey(value, false);
		}
		else if (strncmp(step, "down ", 5) == 0)
			pushKey(value, true);
		else if (strncmp(step, "up ", 3) == 0)
			pushKey(value, false);
		else if (strncmp(step, "shot ", 5) == 0)
			shoot(window, value);
		else if (strncmp(step, "text ", 5) == 0)
		{
			SDL_Event event;
			SDL_zero(event);
			event.type = SDL_EVENT_TEXT_INPUT;
			event.text.text = value;   // the script is never freed
			push(event);
		}
		else if (strcmp(step, "quit") == 0)
		{
			SDL_Event event;
			SDL_zero(event);
			event.type = SDL_EVENT_QUIT;
			push(event);
		}
		else if (*step != 0)
		{
			fprintf(stderr, "screens: unknown step %s\n", step);
			_exit(3);
		}
	}
	if (waiting > 0)
		--waiting;
}

// With SCREENS_SLEEP the clock and the script go on while ES waits or sleeps: it draws nothing then
static bool goesOn(void)
{
	static int isSet = -1;
	if (isSet < 0)
		isSet = getenv("SCREENS_SLEEP") != NULL;
	return isSet == 1 && script != NULL && SDL_IsMainThread();
}

static void pass(int time)
{
	static int left;
	atomic_fetch_add(&ticks, time);
	usleep(200);
	for (left += time; left >= FRAME_MS; left -= FRAME_MS)
		play(SDL_GL_GetCurrentWindow());
}

bool SDL_WaitEventTimeout(SDL_Event* event, Sint32 timeout)
{
	if (!goesOn())
	{
		static bool (*wait)(SDL_Event*, Sint32);
		if (wait == NULL)
			wait = next("SDL_WaitEventTimeout");
		return wait(event, timeout);
	}
	for (Sint32 passed = 0; !SDL_PollEvent(event); ++passed)
	{
		if (timeout >= 0 && passed >= timeout)
			return false;
		pass(1);
	}
	return true;
}

void SDL_Delay(Uint32 time)
{
	if (goesOn())
	{
		pass((int)time);
		return;
	}
	static void (*delay)(Uint32);
	if (delay == NULL)
		delay = next("SDL_Delay");
	delay(time);
}

bool SDL_GL_SwapWindow(SDL_Window* window)
{
	static bool isReady;
	if (!isReady)
	{
		isReady = true;
		script = getenv("SCREENS_SCRIPT") != NULL ? strdup(getenv("SCREENS_SCRIPT")) : NULL;
	}
	play(window);

	static bool (*swap)(SDL_Window*);
	if (swap == NULL)
		swap = next("SDL_GL_SwapWindow");
	const bool result = swap(window);
	atomic_fetch_add(&ticks, FRAME_MS);
	usleep(4000);   // the threads that read the pictures have time to finish
	return result;
}
