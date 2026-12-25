#ifndef GAMECOMPONENT_H
#define GAMECOMPONENT_H

#include "gamegraphicsitem_global.h"

class GameGraphicsItem;

// Lightweight component base class reserving a clean extension path toward ECS.
class GAMEGRAPHICSITEMSHARED_EXPORT GameComponent
{
public:
    GameComponent() = default;
    virtual ~GameComponent() = default;

    virtual void onAttach(GameGraphicsItem *owner) { m_owner = owner; }
    virtual void onDetach() { m_owner = nullptr; }
    virtual void onUpdate(double dt) { Q_UNUSED(dt); }

    GameGraphicsItem *owner() const { return m_owner; }

    void setEnabled(bool enabled) { m_enabled = enabled; }
    bool isEnabled() const { return m_enabled; }

protected:
    GameGraphicsItem *m_owner = nullptr;
    bool m_enabled = true;
};

#endif // GAMECOMPONENT_H
