#include "PreCompiled.h"

#include <chrono>
#include <Inventor/SoDB.h>
#include <Inventor/actions/SoWriteAction.h>
#include <Inventor/nodes/SoSeparator.h>

#include <App/Document.h>
#include <App/DocumentObject.h>
#include <Base/Console.h>
#include <Base/Reader.h>
#include <Base/Writer.h>
#include <Base/Tools.h>

#include "ViewStateBookmark.h"
#include "ViewStateBookmarkManager.h"
#include "Document.h"
#include "Application.h"
#include "View3DInventor.h"
#include "ViewProviderDocumentObject.h"
#include "Selection.h"
#include "MainWindow.h"
#include "Workbench.h"

using namespace Gui;

ViewStateBookmark::ViewStateBookmark()
    : _timestamp(0)
{
}

ViewStateBookmark::ViewStateBookmark(const std::string& name)
    : _name(name)
    , _timestamp(0)
{
}

bool ViewStateBookmark::captureFromDocument(Gui::Document* doc)
{
    if (!doc) {
        return false;
    }

    _timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();

    bool success = true;
    success &= captureVisibility(doc);
    success &= captureSelection(doc);
    success &= captureCamera(doc);
    success &= captureWorkbench();

    return success;
}

bool ViewStateBookmark::captureVisibility(Gui::Document* doc)
{
    _visibilityStates.clear();

    App::Document* appDoc = doc->getDocument();
    if (!appDoc) {
        return false;
    }

    std::vector<App::DocumentObject*> objects = appDoc->getObjects();
    for (App::DocumentObject* obj : objects) {
        ViewProvider* vp = doc->getViewProvider(obj);
        if (vp) {
            auto* vpDoc = dynamic_cast<ViewProviderDocumentObject*>(vp);
            if (vpDoc) {
                bool visible = vpDoc->Visibility.getValue();
                _visibilityStates.emplace_back(obj->getNameInDocument(), visible);
            }
        }
    }

    return true;
}

bool ViewStateBookmark::captureSelection(Gui::Document* doc)
{
    _selectedObjects.clear();

    App::Document* appDoc = doc->getDocument();
    if (!appDoc) {
        return false;
    }

    std::vector<SelectionSingleton::SelObj> selection = Selection().getSelection(appDoc->getName());
    for (const auto& sel : selection) {
        if (sel.pObject) {
            _selectedObjects.emplace_back(
                sel.pObject->getNameInDocument(),
                sel.SubName ? sel.SubName : "",
                sel.x, sel.y, sel.z
            );
        }
    }

    return true;
}

bool ViewStateBookmark::captureCamera(Gui::Document* doc)
{
    _cameraSettings.clear();

    auto views = doc->getMDIViewsOfType(View3DInventor::getClassTypeId());
    if (views.empty()) {
        return false;
    }

    View3DInventor* view3D = static_cast<View3DInventor*>(views.front());
    if (view3D) {
        _cameraSettings = view3D->getCamera();
        return !_cameraSettings.empty();
    }

    return false;
}

bool ViewStateBookmark::captureWorkbench()
{
    Workbench* activeWorkbench = Application::Instance->activeWorkbench();
    if (activeWorkbench) {
        _workbenchName = activeWorkbench->name();
        return true;
    }
    return false;
}

bool ViewStateBookmark::applyToDocument(Gui::Document* doc) const
{
    if (!doc) {
        return false;
    }

    bool success = true;

    if (!_workbenchName.empty() && ViewStateBookmarkManager::instance().getRestoreWorkbenchOnRestore()) {
        success &= applyWorkbench();
    }

    success &= applyVisibility(doc);
    success &= applyCamera(doc);
    
    if (ViewStateBookmarkManager::instance().getRestoreSelectionOnRestore()) {
        success &= applySelection(doc);
    }

    return success;
}

bool ViewStateBookmark::applyVisibility(Gui::Document* doc) const
{
    App::Document* appDoc = doc->getDocument();
    if (!appDoc) {
        return false;
    }

    for (const auto& state : _visibilityStates) {
        App::DocumentObject* obj = appDoc->getObject(state.objectName.c_str());
        if (obj) {
            ViewProvider* vp = doc->getViewProvider(obj);
            if (vp) {
                auto* vpDoc = dynamic_cast<ViewProviderDocumentObject*>(vp);
                if (vpDoc) {
                    vpDoc->Visibility.setValue(state.isVisible);
                }
            }
        }
    }

    return true;
}

bool ViewStateBookmark::applySelection(Gui::Document* doc) const
{
    App::Document* appDoc = doc->getDocument();
    if (!appDoc) {
        return false;
    }

    Selection().clearSelection(appDoc->getName());

    for (const auto& state : _selectedObjects) {
        App::DocumentObject* obj = appDoc->getObject(state.objectName.c_str());
        if (obj) {
            Selection().addSelection(
                appDoc->getName(),
                state.objectName.c_str(),
                state.subName.empty() ? nullptr : state.subName.c_str(),
                state.x, state.y, state.z
            );
        }
    }

    return true;
}

bool ViewStateBookmark::applyCamera(Gui::Document* doc) const
{
    if (_cameraSettings.empty()) {
        return false;
    }

    auto views = doc->getMDIViewsOfType(View3DInventor::getClassTypeId());
    if (views.empty()) {
        return false;
    }

    View3DInventor* view3D = static_cast<View3DInventor*>(views.front());
    if (view3D) {
        return view3D->setCamera(_cameraSettings.c_str());
    }

    return false;
}

bool ViewStateBookmark::applyWorkbench() const
{
    if (_workbenchName.empty()) {
        return false;
    }

    try {
        Application::Instance->activateWorkbench(_workbenchName.c_str());
        return true;
    }
    catch (const Base::Exception& e) {
        Base::Console().Warning("Failed to activate workbench '%s': %s\n",
            _workbenchName.c_str(), e.what());
        return false;
    }
}

void ViewStateBookmark::save(Base::Writer& writer) const
{
    writer.incInd();
    writer.Stream() << writer.ind() << "<Bookmark";
    writer.Stream() << " name=\"" << Base::Tools::encodeAttribute(_name) << "\"";
    if (!_description.empty()) {
        writer.Stream() << " description=\"" << Base::Tools::encodeAttribute(_description) << "\"";
    }
    if (!_workbenchName.empty()) {
        writer.Stream() << " workbench=\"" << Base::Tools::encodeAttribute(_workbenchName) << "\"";
    }
    writer.Stream() << " timestamp=\"" << _timestamp << "\"";
    writer.Stream() << ">" << std::endl;

    writer.incInd();

    if (!_cameraSettings.empty()) {
        writer.Stream() << writer.ind() << "<Camera settings=\""
            << Base::Tools::encodeAttribute(_cameraSettings) << "\"/>" << std::endl;
    }

    if (!_visibilityStates.empty()) {
        writer.Stream() << writer.ind() << "<VisibilityStates Count=\"" << _visibilityStates.size() << "\">" << std::endl;
        writer.incInd();
        for (const auto& state : _visibilityStates) {
            writer.Stream() << writer.ind() << "<ObjectState name=\""
                << Base::Tools::encodeAttribute(state.objectName)
                << "\" visible=\"" << (state.isVisible ? "true" : "false") << "\"/>" << std::endl;
        }
        writer.decInd();
        writer.Stream() << writer.ind() << "</VisibilityStates>" << std::endl;
    }

    if (!_selectedObjects.empty()) {
        writer.Stream() << writer.ind() << "<Selection Count=\"" << _selectedObjects.size() << "\">" << std::endl;
        writer.incInd();
        for (const auto& obj : _selectedObjects) {
            writer.Stream() << writer.ind() << "<SelectedObject name=\""
                << Base::Tools::encodeAttribute(obj.objectName) << "\"";
            if (!obj.subName.empty()) {
                writer.Stream() << " subname=\"" << Base::Tools::encodeAttribute(obj.subName) << "\"";
            }
            writer.Stream() << " x=\"" << obj.x << "\" y=\"" << obj.y << "\" z=\"" << obj.z << "\"/>" << std::endl;
        }
        writer.decInd();
        writer.Stream() << writer.ind() << "</Selection>" << std::endl;
    }

    writer.decInd();
    writer.Stream() << writer.ind() << "</Bookmark>" << std::endl;
    writer.decInd();
}

void ViewStateBookmark::restore(Base::XMLReader& reader)
{
    reader.readElement("Bookmark");

    _name = reader.getAttribute("name");
    if (reader.hasAttribute("description")) {
        _description = reader.getAttribute("description");
    }
    if (reader.hasAttribute("workbench")) {
        _workbenchName = reader.getAttribute("workbench");
    }
    if (reader.hasAttribute("timestamp")) {
        _timestamp = std::stoll(reader.getAttribute("timestamp"));
    }

    _cameraSettings.clear();
    _visibilityStates.clear();
    _selectedObjects.clear();

    while (reader.isNameElement("Camera") ||
           reader.isNameElement("VisibilityStates") ||
           reader.isNameElement("Selection"))
    {
        if (reader.isNameElement("Camera")) {
            reader.readElement("Camera");
            _cameraSettings = reader.getAttribute("settings");
        }
        else if (reader.isNameElement("VisibilityStates")) {
            reader.readElement("VisibilityStates");
            int count = reader.getAttribute<int>("Count");
            for (int i = 0; i < count && reader.isNameElement("ObjectState"); ++i) {
                reader.readElement("ObjectState");
                std::string name = reader.getAttribute("name");
                bool visible = (std::string(reader.getAttribute("visible")) == "true");
                _visibilityStates.emplace_back(name, visible);
            }
            reader.readEndElement("VisibilityStates");
        }
        else if (reader.isNameElement("Selection")) {
            reader.readElement("Selection");
            int count = reader.getAttribute<int>("Count");
            for (int i = 0; i < count && reader.isNameElement("SelectedObject"); ++i) {
                reader.readElement("SelectedObject");
                std::string name = reader.getAttribute("name");
                std::string subname;
                if (reader.hasAttribute("subname")) {
                    subname = reader.getAttribute("subname");
                }
                float x = reader.hasAttribute("x") ? static_cast<float>(reader.getAttribute<double>("x")) : 0.0f;
                float y = reader.hasAttribute("y") ? static_cast<float>(reader.getAttribute<double>("y")) : 0.0f;
                float z = reader.hasAttribute("z") ? static_cast<float>(reader.getAttribute<double>("z")) : 0.0f;
                _selectedObjects.emplace_back(name, subname, x, y, z);
            }
            reader.readEndElement("Selection");
        }
    }

    reader.readEndElement("Bookmark");
}
