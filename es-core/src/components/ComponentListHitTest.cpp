#include "components/ComponentList.h"

#include "renderers/Renderer.h"

bool ComponentList::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	Transform4x4f trans = parentTransform * getTransform();

	bool ret = false;

	mHotRow = -1;

	auto rect = Renderer::getScreenRect(trans, getSize(), true);
	if (x != -1 && y != -1 && rect.contains(x, y))
	{
		ret = true;

		Transform4x4f ti = trans;
		ti.translate(0, -mCameraOffset);

		float ry = 0;

		for (unsigned int i = 0; i < mEntries.size(); i++)
		{
			auto& entry = mEntries.at(i);
			float rowHeight = getRowHeight(entry.data);

			if (entry.data.selectable && ry - mCameraOffset + rowHeight >= 0)
			{
				rect = Renderer::getScreenRect(ti, Vector2f(getSize().x(), rowHeight), true);
				if (rect.contains(x, y))
				{
					mHotRow = i;
					break;
				}
			}

			ti.translate(0, rowHeight);
			ry += rowHeight;
			if (ry - mCameraOffset > mSize.y())
				break;
		}

		if (pResult != nullptr)
			pResult->push_back(this);
	}

	trans.translate(0, -mCameraOffset);

	for (int i = 0; i < (int)getChildCount(); i++)
		ret |= getChild(i)->hitTest(x, y, trans, pResult);

	return ret;
}
