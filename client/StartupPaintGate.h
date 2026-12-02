#pragma once

// The first-frame gate. Grain stays off until release() runs once.
class StartupPaintGate
{
public:
    bool released() const { return m_released; }

    // True the first time the gate opens.
    bool release()
    {
        if (m_released)
            return false;
        m_released = true;
        return true;
    }

private:
    bool m_released{false};
};
