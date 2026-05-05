#pragma once

#include <string>
#include <vector>
#include <map>
#include <FCGlobal.h>

namespace Base
{
class Writer;
class XMLReader;
}

namespace App
{
class DocumentObject;
}

namespace Gui
{
class Document;
class View3DInventor;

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

class GuiExport ViewStateBookmark
{
public:
    ViewStateBookmark();
    explicit ViewStateBookmark(const std::string& name);
    ~ViewStateBookmark() = default;

    void setName(const std::string& name)
    {
        _name = name;
    }
    const std::string& getName() const
    {
        return _name;
    }

    void setDescription(const std::string& desc)
    {
        _description = desc;
    }
    const std::string& getDescription() const
    {
        return _description;
    }

    void setCameraSettings(const std::string& settings)
    {
        _cameraSettings = settings;
    }
    const std::string& getCameraSettings() const
    {
        return _cameraSettings;
    }

    void setWorkbenchName(const std::string& name)
    {
        _workbenchName = name;
    }
    const std::string& getWorkbenchName() const
    {
        return _workbenchName;
    }

    void setVisibilityStates(const std::vector<ObjectVisibilityState>& states)
    {
        _visibilityStates = states;
    }
    const std::vector<ObjectVisibilityState>& getVisibilityStates() const
    {
        return _visibilityStates;
    }
    std::vector<ObjectVisibilityState>& getVisibilityStates()
    {
        return _visibilityStates;
    }

    void setSelectedObjects(const std::vector<SelectedObjectState>& objects)
    {
        _selectedObjects = objects;
    }
    const std::vector<SelectedObjectState>& getSelectedObjects() const
    {
        return _selectedObjects;
    }
    std::vector<SelectedObjectState>& getSelectedObjects()
    {
        return _selectedObjects;
    }

    void setTimestamp(long long ts)
    {
        _timestamp = ts;
    }
    long long getTimestamp() const
    {
        return _timestamp;
    }

    void save(Base::Writer& writer) const;
    void restore(Base::XMLReader& reader);

    bool captureFromDocument(Gui::Document* doc);
    bool applyToDocument(Gui::Document* doc) const;

    bool isValid() const
    {
        return !_name.empty();
    }

private:
    bool captureVisibility(Gui::Document* doc);
    bool captureSelection(Gui::Document* doc);
    bool captureCamera(Gui::Document* doc);
    bool captureWorkbench();

    bool applyVisibility(Gui::Document* doc) const;
    bool applySelection(Gui::Document* doc) const;
    bool applyCamera(Gui::Document* doc) const;
    bool applyWorkbench() const;

private:
    std::string _name;
    std::string _description;
    std::string _cameraSettings;
    std::string _workbenchName;
    std::vector<ObjectVisibilityState> _visibilityStates;
    std::vector<SelectedObjectState> _selectedObjects;
    long long _timestamp {0};
};

}
