#include "anim/StoryPlayer.h"

#include "es_rust_storyboards.h"

Storyboards takeStoryboards(EsStoryboards* storyboards)
{
	return storyboards != nullptr ? Storyboards(storyboards, [](const EsStoryboards* s)
	                                    { es_storyboards_free(const_cast<EsStoryboards*>(s)); })
	                              : nullptr;
}

Storyboards copyStoryboards(const Storyboards& storyboards)
{
	return takeStoryboards(es_storyboards_copy(storyboards.get()));
}
