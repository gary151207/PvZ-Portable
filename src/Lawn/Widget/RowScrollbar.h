#pragma once

#include <algorithm>

#include "graphics/Graphics.h"
#include "widget/ScrollbarWidget.h"
#include "widget/ScrollListener.h"

// Keep the thumb continuous while the contents snap to whole rows.
class RowScrollbar : public Sexy::ScrollbarWidget
{
public:
	explicit RowScrollbar(Sexy::ScrollListener* listener) : ScrollbarWidget(0, listener) {}

	void ButtonMouseEnter(int) override {}
	void ButtonMouseLeave(int) override {}
	void ButtonMouseMove(int, int, int) override {}

	int FirstRow() const { return static_cast<int>(mValue + 0.5); }

	void Scroll(int delta)
	{
		if (mVisible && delta && !mPressedOnThumb)
			SetValue(FirstRow() + (delta < 0 ? 1 : -1));
	}

	void DrawThumb(Sexy::Graphics* g, int x, int y, int width, int height) override
	{
		ScrollbarWidget::DrawThumb(g, x, y, width, height);
		g->SetColor(mPressedOnThumb ? Sexy::Color(75, 116, 51) : Sexy::Color(112, 155, 70));
		g->FillRect(x + 2, y + 2, width - 4, height - 4);
		g->SetColor(Sexy::Color(230, 241, 183));
		for (int offset = -6; offset <= 6; offset += 6)
			g->FillRect(x + 8, y + height / 2 + offset, width - 16, 2);
	}

	int GetThumbSize() override
	{
		// Leave room for a finger to slide even when only one extra row exists.
		return std::min(ScrollbarWidget::GetThumbSize(), 90);
	}
};
