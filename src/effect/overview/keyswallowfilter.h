#pragma once

#include <input.h>

#include <QSet>

#include <functional>

namespace Konveyor
{

class KeySwallowFilter final : public KWin::InputEventFilter
{
public:
    using Wants = std::function<bool(const KWin::KeyboardKeyEvent &)>;

    explicit KeySwallowFilter(Wants wants);

    bool keyboardKey(KWin::KeyboardKeyEvent *event) override;

    void reset();

private:
    Wants m_wants;
    QSet<quint32> m_swallowed;
};

}
