#include "common.h"
#include "gui/input/TouchEvent.h"
#include "AppBarView.h"

#define BUTTON_SIZE     32
#define TOUCH_EXPAND    8

AppBarView::AppBarView(int x, int y, Orientation orientation,
    int startButtonCount, int endButtonCount, const MaterialColorScheme* materialColorScheme)
    : _orientation(orientation)
    , _buttons(std::make_unique<IconButtonView*[]>(startButtonCount + endButtonCount))
    , _buttonVisible(std::make_unique<bool[]>(startButtonCount + endButtonCount))
    , _startButtonCount(startButtonCount), _endButtonCount(endButtonCount)
{
    SetPosition(x, y);

    for (int i = 0; i < _startButtonCount + _endButtonCount; i++)
        _buttonVisible[i] = true;
}

AppBarView::~AppBarView()
{
    for (int i = 0; i < _startButtonCount + _endButtonCount; i++)
    {
        delete _buttons[i];
        _buttons[i] = nullptr;
    }
}

Rectangle AppBarView::GetBounds() const
{
    if (_orientation == Orientation::Horizontal)
        return Rectangle(0, _position.y, 256, BUTTON_SIZE);
    else
        return Rectangle(_position.x, 0, BUTTON_SIZE, 192);
}

void AppBarView::Update()
{
    if (_orientation == Orientation::Horizontal)
        UpdateButtonPositionsHorizontal();
    else
        UpdateButtonPositionsVertical();

    ViewContainer::Update();
}

View* AppBarView::MoveFocus(View* currentFocus, FocusMoveDirection direction, View* source)
{
    int idx = FindButtonIndex(currentFocus);
    if (idx >= 0 && !_buttonVisible[idx])
    {
        const int firstVisibleButton = FindFirstVisibleButtonIndex();
        return firstVisibleButton >= 0 ? _buttons[firstVisibleButton] : nullptr;
    }

    if (idx >= 0)
    {
        if (_orientation == Orientation::Horizontal)
        {
            if (direction == FocusMoveDirection::Left)
                idx--;
            else if (direction == FocusMoveDirection::Right)
                idx++;
            else
                return View::MoveFocus(currentFocus, direction, this);
        }
        else
        {
            if (direction == FocusMoveDirection::Up)
                idx--;
            else if (direction == FocusMoveDirection::Down)
                idx++;
            else
                return View::MoveFocus(currentFocus, direction, this);
        }

        while (idx >= 0 && idx < _startButtonCount + _endButtonCount && !_buttonVisible[idx])
        {
            if ((_orientation == Orientation::Horizontal && direction == FocusMoveDirection::Left)
                || (_orientation == Orientation::Vertical && direction == FocusMoveDirection::Up))
            {
                idx--;
            }
            else if ((_orientation == Orientation::Horizontal && direction == FocusMoveDirection::Right)
                || (_orientation == Orientation::Vertical && direction == FocusMoveDirection::Down))
            {
                idx++;
            }
            else
            {
                break;
            }
        }

        if (idx < 0 || idx >= _startButtonCount + _endButtonCount || !_buttonVisible[idx])
            return nullptr;

        return _buttons[idx];
    }
    else if ((_orientation == Orientation::Horizontal && (direction == FocusMoveDirection::Up || direction == FocusMoveDirection::Down)) ||
             (_orientation == Orientation::Vertical && (direction == FocusMoveDirection::Left || direction == FocusMoveDirection::Right)))
    {
        if (currentFocus == nullptr)
        {
            const int firstVisibleButton = FindFirstVisibleButtonIndex();
            return firstVisibleButton >= 0 ? _buttons[firstVisibleButton] : nullptr;
        }
        Point curFocusPoint = currentFocus->GetBounds().GetCenter();
        s64 bestDistance = std::numeric_limits<s64>::max();
        View* nearestButton = nullptr;
        for (int i = 0; i < _startButtonCount + _endButtonCount; i++)
        {
            if (!_buttonVisible[i])
                continue;

            s64 distance = curFocusPoint.DistanceSquaredTo(_buttons[i]->GetBounds().GetCenter());
            if (distance < bestDistance)
            {
                bestDistance = distance;
                nearestButton = _buttons[i];
            }
        }
        return nearestButton;
    }
    else
        return View::MoveFocus(currentFocus, direction, this);
}

void AppBarView::Focus(FocusManager& focusManager, int button)
{
    if (button >= 0 && button < _startButtonCount + _endButtonCount && _buttonVisible[button])
    {
        focusManager.Focus(_buttons[button]);
        return;
    }

    const int firstVisibleButton = FindFirstVisibleButtonIndex();
    if (firstVisibleButton >= 0)
        focusManager.Focus(_buttons[firstVisibleButton]);
}

void AppBarView::UpdateButtonPositionsHorizontal()
{
    static constexpr int HIDDEN_X = -BUTTON_SIZE;
    static constexpr int HIDDEN_Y = -BUTTON_SIZE;

    int x = 0;
    for (int i = 0; i < _startButtonCount; i++)
    {
        if (_buttonVisible[i])
        {
            _buttons[i]->SetPosition(x, _position.y);
            x += BUTTON_SIZE;
        }
        else
        {
            _buttons[i]->SetPosition(HIDDEN_X, HIDDEN_Y);
        }
    }

    x = 256;
    for (int i = _startButtonCount + _endButtonCount - 1; i >= _startButtonCount; i--)
    {
        if (_buttonVisible[i])
        {
            x -= BUTTON_SIZE;
            _buttons[i]->SetPosition(x, _position.y);
        }
        else
        {
            _buttons[i]->SetPosition(HIDDEN_X, HIDDEN_Y);
        }
    }
}

void AppBarView::UpdateButtonPositionsVertical()
{
    static constexpr int HIDDEN_X = -BUTTON_SIZE;
    static constexpr int HIDDEN_Y = -BUTTON_SIZE;

    int y = 0;
    for (int i = 0; i < _startButtonCount; i++)
    {
        if (_buttonVisible[i])
        {
            _buttons[i]->SetPosition(_position.x, y);
            y += BUTTON_SIZE;
        }
        else
        {
            _buttons[i]->SetPosition(HIDDEN_X, HIDDEN_Y);
        }
    }

    y = 192;
    for (int i = _startButtonCount + _endButtonCount - 1; i >= _startButtonCount; i--)
    {
        if (_buttonVisible[i])
        {
            y -= BUTTON_SIZE;
            _buttons[i]->SetPosition(_position.x, y);
        }
        else
        {
            _buttons[i]->SetPosition(HIDDEN_X, HIDDEN_Y);
        }
    }
}

int AppBarView::FindButtonIndex(const View* view) const
{
    for (int i = 0; i < _startButtonCount + _endButtonCount; i++)
    {
        if (_buttons[i] == view)
        {
            return i;
        }
    }

    return -1;
}

int AppBarView::FindFirstVisibleButtonIndex() const
{
    for (int i = 0; i < _startButtonCount + _endButtonCount; i++)
    {
        if (_buttonVisible[i])
            return i;
    }

    return -1;
}

bool AppBarView::HandleTouch(const TouchEvent& event, FocusManager& focusManager)
{
    if (event.type == TouchEventType::Down)
    {
        _touchPressedButton = -1;
        for (int i = 0; i < _startButtonCount + _endButtonCount; i++)
        {
            if (!_buttonVisible[i])
                continue;

            Rectangle hitBounds(
                _buttons[i]->GetBounds().GetX() - TOUCH_EXPAND,
                _buttons[i]->GetBounds().GetY() - TOUCH_EXPAND,
                _buttons[i]->GetBounds().GetWidth() + TOUCH_EXPAND * 2,
                _buttons[i]->GetBounds().GetHeight() + TOUCH_EXPAND * 2);
            if (hitBounds.Contains(event.position))
            {
                _touchPressedButton = i;
                focusManager.Focus(_buttons[i]);
                return true;
            }
        }
    }
    else if (event.type == TouchEventType::Up)
    {
        int dx = event.position.x - event.startPosition.x;
        int dy = event.position.y - event.startPosition.y;
        int absDx = dx < 0 ? -dx : dx;
        int absDy = dy < 0 ? -dy : dy;

        bool quickTap = event.holdFrames <= TOUCH_TAP_MAX_FRAMES
                     && absDx <= TOUCH_TAP_MAX_DRIFT && absDy <= TOUCH_TAP_MAX_DRIFT;

        if (quickTap)
        {
            if (_touchPressedButton >= 0)
            {
                focusManager.Focus(_buttons[_touchPressedButton]);
                _buttons[_touchPressedButton]->ActivateAction();
                _touchPressedButton = -1;
                return true;
            }

            for (int i = 0; i < _startButtonCount + _endButtonCount; i++)
            {
                if (!_buttonVisible[i])
                    continue;

                Rectangle hitBounds(
                    _buttons[i]->GetBounds().GetX() - TOUCH_EXPAND,
                    _buttons[i]->GetBounds().GetY() - TOUCH_EXPAND,
                    _buttons[i]->GetBounds().GetWidth() + TOUCH_EXPAND * 2,
                    _buttons[i]->GetBounds().GetHeight() + TOUCH_EXPAND * 2);
                if (hitBounds.Contains(event.startPosition) || hitBounds.Contains(event.position))
                {
                    focusManager.Focus(_buttons[i]);
                    _buttons[i]->ActivateAction();
                    _touchPressedButton = -1;
                    return true;
                }
            }
        }
        _touchPressedButton = -1;
    }
    else if (event.type == TouchEventType::Move)
    {
        for (int i = 0; i < _startButtonCount + _endButtonCount; i++)
        {
            if (!_buttonVisible[i])
                continue;

            Rectangle hitBounds(
                _buttons[i]->GetBounds().GetX() - TOUCH_EXPAND,
                _buttons[i]->GetBounds().GetY() - TOUCH_EXPAND,
                _buttons[i]->GetBounds().GetWidth() + TOUCH_EXPAND * 2,
                _buttons[i]->GetBounds().GetHeight() + TOUCH_EXPAND * 2);
            if (hitBounds.Contains(event.position))
            {
                focusManager.Focus(_buttons[i]);
                return true;
            }
        }

        if (_touchPressedButton >= 0)
            return true;
    }
    return false;
}
