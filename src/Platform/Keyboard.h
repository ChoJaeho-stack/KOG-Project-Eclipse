#pragma once

#include <array>
#include <cstddef>

class Keyboard {
public:
    void Set(std::size_t key, bool down) noexcept
    {
        if (key < keys_.size()) {
            if (down && !keys_[key]) {
                pressed_[key] = true;
            }
            keys_[key] = down;
        }
    }

    bool IsDown(std::size_t key) const noexcept
    {
        return key < keys_.size() && keys_[key];
    }

    bool TakePress(std::size_t key) noexcept
    {
        if (key >= pressed_.size()) {
            return false;
        }
        const bool result = pressed_[key];
        pressed_[key] = false;
        return result;
    }

    bool TakeEitherPress(std::size_t first, std::size_t second) noexcept
    {
        const bool firstPressed = TakePress(first);
        const bool secondPressed = TakePress(second);
        return firstPressed || secondPressed;
    }

    void Reset() noexcept
    {
        keys_.fill(false);
        pressed_.fill(false);
    }

private:
    std::array<bool, 256> keys_{};
    std::array<bool, 256> pressed_{};
};
