// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>
#include <vector>
#include <FCGlobal.h>

namespace Gui
{

struct GuiExport ObjectVisibilityState
{
    std::string objectName;
    bool isVisible;

    ObjectVisibilityState()
        : isVisible(true)
    {}
    ObjectVisibilityState(const std::string& name, bool visible)
        : objectName(name)
        , isVisible(visible)
    {}
};

struct GuiExport SelectedObjectState
{
    std::string objectName;
    std::string subName;
    float x, y, z;

    SelectedObjectState()
        : x(0.0f)
        , y(0.0f)
        , z(0.0f)
    {}
    SelectedObjectState(const std::string& name, const std::string& sub = "", float px = 0, float py = 0, float pz = 0)
        : objectName(name)
        , subName(sub)
        , x(px)
        , y(py)
        , z(pz)
    {}
};

struct GuiExport ViewStateSnapshot
{
    std::string name;
    std::string description;
    std::string cameraSettings;
    std::string workbenchName;
    std::vector<ObjectVisibilityState> visibilityStates;
    std::vector<SelectedObjectState> selectedObjects;
    long long timestamp;

    ViewStateSnapshot()
        : timestamp(0)
    {}

    explicit ViewStateSnapshot(const std::string& snapshotName)
        : name(snapshotName)
        , timestamp(0)
    {}

    bool isValid() const
    {
        return !name.empty() || !cameraSettings.empty() || !visibilityStates.empty()
            || !selectedObjects.empty() || !workbenchName.empty();
    }

    void clear()
    {
        name.clear();
        description.clear();
        cameraSettings.clear();
        workbenchName.clear();
        visibilityStates.clear();
        selectedObjects.clear();
        timestamp = 0;
    }
};

}
