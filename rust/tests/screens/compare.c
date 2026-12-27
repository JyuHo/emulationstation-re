// compare <tolerance> <picture> <picture> <differences>: how many pixels differ, and by how much. 0 if none does

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <stdio.h>
#include <stdlib.h>

static SDL_Surface* load(const char* path)
{
	SDL_Surface* file = IMG_Load(path);
	SDL_Surface* picture = file != NULL ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : NULL;
	SDL_DestroySurface(file);
	if (picture == NULL)
	{
		printf("cannot read %s\n", path);
		exit(2);
	}
	return picture;
}

int main(int argc, char** argv)
{
	if (argc < 5)
		return 2;
	SDL_Surface* a = load(argv[2]);
	SDL_Surface* b = load(argv[3]);
	const int tolerance = atoi(argv[1]);
	if (a->w != b->w || a->h != b->h)
	{
		printf("%dx%d and %dx%d\n", a->w, a->h, b->w, b->h);
		return 1;
	}
	int count = 0, most = 0, left = a->w, right = 0, top = a->h, bottom = 0;
	for (int y = 0; y < a->h; ++y)
		for (int x = 0; x < a->w; ++x)
		{
			unsigned char* p = (unsigned char*)a->pixels + y * a->pitch + x * 4;
			const unsigned char* q = (unsigned char*)b->pixels + y * b->pitch + x * 4;
			int difference = 0;
			for (int i = 0; i < 3; ++i)
				difference = SDL_max(difference, abs(p[i] - q[i]));
			if (difference > tolerance)
			{
				++count;
				most = SDL_max(most, difference);
				left = SDL_min(left, x), right = SDL_max(right, x);
				top = SDL_min(top, y), bottom = SDL_max(bottom, y);
			}
			// What differs is red on the darkened picture
			p[0] = difference > tolerance ? 255 : p[0] / 4;
			p[1] = difference > tolerance ? 0 : p[1] / 4;
			p[2] = difference > tolerance ? 0 : p[2] / 4;
		}
	if (count == 0)
		return 0;
	printf("%d pixels differ, by %d at most, in %d,%d-%d,%d\n", count, most, left, top, right, bottom);
	IMG_SavePNG(a, argv[4]);
	return 1;
}
