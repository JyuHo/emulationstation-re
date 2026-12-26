// The children of a component before the port to Rust: what GuiComponent did (GuiComponentChildren.cpp), without what
// is not about the tree.
#pragma once

#include <algorithm>
#include <vector>

namespace OldComponentTree
{
	struct Component
	{
		Component* mParent = nullptr;
		std::vector<Component*> mChildren;
		float mZIndex = 0;
		bool mShowing = false;
		bool mChildZIndexDirty = false;
		int errors = 0;

		void addChild(Component* cmp)
		{
			mChildren.push_back(cmp);

			if (cmp->mParent)
				cmp->mParent->removeChild(cmp);

			cmp->setParent(this);
			cmp->mShowing = mShowing;
		}

		void removeChild(Component* cmp)
		{
			if (!cmp->mParent)
				return;

			if (cmp->mParent != this)
				++errors;

			cmp->setParent(nullptr);

			for (auto i = mChildren.cbegin(); i != mChildren.cend(); i++)
			{
				if (*i == cmp)
				{
					mChildren.erase(i);
					return;
				}
			}
		}

		void clearChildren()
		{
			mChildren.clear();
		}

		void sortChildren()
		{
			std::stable_sort(mChildren.begin(), mChildren.end(), [](Component* a, Component* b)
			    { return b->mZIndex > a->mZIndex; });
		}

		void setParent(Component* parent)
		{
			mParent = parent;

			if (mParent != nullptr)
				mShowing = mParent->mShowing;
		}

		void setZIndex(float z)
		{
			if (mZIndex == z)
				return;

			mZIndex = z;

			if (mParent != nullptr)
				mParent->mChildZIndexDirty = true;
		}

		bool isChild(Component* cmp)
		{
			for (auto i = mChildren.cbegin(); i != mChildren.cend(); i++)
				if (*i == cmp)
					return true;

			return false;
		}
	};
}   // namespace OldComponentTree
