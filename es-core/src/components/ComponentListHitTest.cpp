#include "components/ComponentList.h"

#include "renderers/Renderer.h"

namespace
{
	struct Pointer
	{
		int x;
		int y;
		const Transform4x4f& trans;
	};

	bool isUnder(void* context, const float* area)
	{
		const Pointer& pointer = *static_cast<const Pointer*>(context);
		Transform4x4f trans = pointer.trans;
		trans.translate(area[0], area[1]);
		return Renderer::getScreenRect(trans, Vector2f(area[2], area[3]), true).contains(pointer.x, pointer.y);
	}
}   // namespace

bool ComponentList::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	Transform4x4f trans = parentTransform * getTransform();

	bool ret = false;

	es_strip_point(state(), nullptr, nullptr);

	auto rect = Renderer::getScreenRect(trans, getSize(), true);
	if (x != -1 && y != -1 && rect.contains(x, y))
	{
		ret = true;

		Pointer pointer = { x, y, trans };
		updateRows();
		es_strip_point(state(), &pointer, isUnder);

		if (pResult != nullptr)
			pResult->push_back(this);
	}

	trans.translate(0, -es_strip_camera(state()));

	for (int i = 0; i < (int)getChildCount(); i++)
		ret |= getChild(i)->hitTest(x, y, trans, pResult);

	return ret;
}
