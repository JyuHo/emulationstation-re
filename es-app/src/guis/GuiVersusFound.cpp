#include "guis/GuiVersusFound.h"

#include "LocaleES.h"
#include "Window.h"
#include "versus/VersusQuickMatch.h"

namespace
{
	// False when it is too late
	bool reply(VersusAnswer& answer, VersusReply given)
	{
		auto before = VersusReply::None;
		return answer.compare_exchange_strong(before, given);
	}
}   // namespace

GuiVersusFound::GuiVersusFound(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer)
    : GuiMsgBox(
          window, search->versus()->name + "\n\n" + _("OPPONENT FOUND:") + " " + search->opponent() + "\n" + _("You have 25 seconds to answer."),
          _("PLAY"), [window, search, answer]
          {
	          if (reply(*answer, VersusReply::Yes))
		          VersusQuickMatch::meet(window, search); },
          _("REFUSE"), [answer]
          { reply(*answer, VersusReply::No); }),
      mAnswer(answer)
{
}

void GuiVersusFound::show(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer)
{
	if (*answer != VersusReply::None)
		return;
	window->cancelScreenSaver();
	window->pushGui(new GuiVersusFound(window, search, answer));
}

void GuiVersusFound::update(int deltaTime)
{
	GuiMsgBox::update(deltaTime);
	if (*mAnswer == VersusReply::Late)
		delete this;
}
