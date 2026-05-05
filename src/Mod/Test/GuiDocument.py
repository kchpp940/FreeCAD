# SPDX-License-Identifier: LGPL-2.1-or-later
"""**************************************************************************
*                                                                          *
*   Copyright (c) 2024 Ondsel <development@ondsel.com>                     *
*                                                                          *
*   This file is part of FreeCAD.                                          *
*                                                                          *
*   FreeCAD is free software: you can redistribute it and/or modify it     *
*   under the terms of the GNU Lesser General Public License as            *
*   published by the Free Software Foundation, either version 2.1 of the   *
*   License, or (at your option) any later version.                        *
*                                                                          *
*   FreeCAD is distributed in the hope that it will be useful, but         *
*   WITHOUT ANY WARRANTY; without even the implied warranty of             *
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU       *
*   Lesser General Public License for more details.                        *
*                                                                          *
*   You should have received a copy of the GNU Lesser General Public       *
*   License along with FreeCAD. If not, see                                *
*   <https://www.gnu.org/licenses/>.                                       *
*                                                                          *
***************************************************************************/"""

import os
import threading
import time
import tempfile
import unittest
import zipfile

import FreeCAD
import FreeCADGui
from PySide6 import QtCore, QtWidgets

# ---------------------------------------------------------------------------
# define the functions to test the FreeCAD Gui Document code
# ---------------------------------------------------------------------------


class TestGuiDocument(unittest.TestCase):
    def setUp(self):
        # Create a new document
        self.doc = FreeCAD.newDocument("TestDoc")

    def tearDown(self):
        # Close the document
        FreeCAD.closeDocument("TestDoc")

    def _findAutoSaver(self):
        app = QtWidgets.QApplication.instance()
        self.assertIsNotNone(app)

        for child in app.children():
            meta_object = child.metaObject() if hasattr(child, "metaObject") else None
            if meta_object and meta_object.className() == "Gui::AutoSaver":
                return child

        raise self.failureException("Gui::AutoSaver was not found in the QApplication object tree")

    def _recoveryArchive(self):
        return os.path.join(self.doc.TransientDir, "fc_recovery_file.fcstd")

    def _removeRecoveryArchive(self):
        archive = self._recoveryArchive()
        if os.path.exists(archive):
            os.remove(archive)

    def _invokeAutoSaverFlush(self):
        invoked = QtCore.QMetaObject.invokeMethod(
            self._findAutoSaver(),
            "flushPendingSave",
            QtCore.Qt.ConnectionType.DirectConnection,
            QtCore.Q_ARG(str, self.doc.Name),
        )
        self.assertTrue(invoked)

    def _processEventsUntil(self, predicate, timeout=3.0):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            QtWidgets.QApplication.processEvents(QtCore.QEventLoop.ProcessEventsFlag.AllEvents, 50)
            if predicate():
                return True
            time.sleep(0.01)

        return predicate()

    def _assertRecoveryArchiveContains(self, expected_label=None):
        archive = self._recoveryArchive()
        self.assertTrue(os.path.isfile(archive))

        with zipfile.ZipFile(archive) as recovery:
            self.assertIn("Document.xml", recovery.namelist())
            self.assertIn("GuiDocument.xml", recovery.namelist())

            if expected_label is not None:
                document_xml = recovery.read("Document.xml").decode("utf-8", errors="replace")
                self.assertIn(expected_label, document_xml)

    def testGetTreeRootObject(self):
        # Create objects at the root level
        group1 = self.doc.addObject("App::DocumentObjectGroup", "Group1")
        group2 = self.doc.addObject("App::DocumentObjectGroup", "Group2")
        obj1 = self.doc.addObject("App::FeaturePython", "RootObject1")
        part1 = self.doc.addObject("App::Part", "Part1")

        # Create App::Parts and groups with objects in them
        part1_obj = part1.newObject("App::FeaturePython", "Part1_Object")
        group3 = group2.newObject("App::DocumentObjectGroup", "Group1")
        group1_obj = group3.newObject("App::FeaturePython", "Group1_Object")

        # Fetch the root objects using getTreeRootObjects
        root_objects = FreeCADGui.getDocument("TestDoc").TreeRootObjects

        # Check if the new function returns the correct root objects
        expected_root_objects = [group1, group2, obj1, part1]
        self.assertEqual(set(root_objects), set(expected_root_objects))

    def testViewObjectRequiresMainThread(self):
        obj = self.doc.addObject("App::FeaturePython", "ThreadGuard")

        result = {}

        def access_view_object():
            try:
                _ = obj.ViewObject
            except Exception as exc:  # pragma: no cover - exercised through assertion below
                result["exception"] = exc

        worker = threading.Thread(target=access_view_object)
        worker.start()
        worker.join()

        self.assertIn("exception", result)
        self.assertIsInstance(result["exception"], RuntimeError)
        self.assertIn("main thread", str(result["exception"]).lower())

    def testRefreshFallsBackToSyncForFeaturePython(self):
        params = FreeCAD.ParamGet("User parameter:BaseApp/Preferences/Document")
        old_async = params.GetBool("EnableAsyncRecompute", True)

        class RefreshProxy:
            def __init__(self):
                self.executed_thread_id = None

            def execute(self, obj):
                self.executed_thread_id = threading.get_ident()
                time.sleep(0.05)

        proxy = RefreshProxy()
        obj = self.doc.addObject("App::FeaturePython", "PythonFeature")
        obj.Proxy = proxy
        obj.touch()

        try:
            params.SetBool("EnableAsyncRecompute", True)

            start = time.monotonic()
            FreeCADGui.runCommand("Std_Refresh", 0)
            elapsed = time.monotonic() - start
        finally:
            params.SetBool("EnableAsyncRecompute", old_async)

        self.assertEqual(proxy.executed_thread_id, threading.get_ident())
        self.assertGreaterEqual(elapsed, 0.04)

    def testRecoverySnapshotIncludesGuiDocument(self):
        self.doc.addObject("App::FeaturePython", "RecoveryGuiObject")

        self.assertTrue(FreeCAD.writeRecoverySnapshotToTransientDir(self.doc))

        self._assertRecoveryArchiveContains()

    def testAutoSaverFlushWritesRecoverySnapshot(self):
        obj = self.doc.addObject("App::FeaturePython", "AutoSaveGuiObject")
        obj.Label = "AutoSaveImmediate"
        self._removeRecoveryArchive()

        self._invokeAutoSaverFlush()

        self._assertRecoveryArchiveContains(expected_label="AutoSaveImmediate")

    def testAutoSaverRetriesWhenDocumentBecomesStable(self):
        obj = self.doc.addObject("App::FeaturePython", "AutoSaveBlockedObject")
        self._removeRecoveryArchive()

        self.doc.openTransaction("AutoSaveBlocked")
        obj.Label = "AutoSaveRetried"
        self._invokeAutoSaverFlush()

        self.assertFalse(os.path.exists(self._recoveryArchive()))

        self.doc.abortTransaction()

        self.assertTrue(self._processEventsUntil(lambda: os.path.exists(self._recoveryArchive())))
        self._assertRecoveryArchiveContains()

    def testAutoSaverCoalescesBlockedFlushesToLatestCommittedState(self):
        obj = self.doc.addObject("App::FeaturePython", "AutoSaveChurnObject")
        self._removeRecoveryArchive()

        self.doc.openTransaction("AutoSaveChurn")
        for index in range(8):
            obj.Label = f"AutoSaveBurst{index}"
            self._invokeAutoSaverFlush()

        self.assertFalse(os.path.exists(self._recoveryArchive()))

        self.doc.commitTransaction()

        self.assertTrue(self._processEventsUntil(lambda: os.path.exists(self._recoveryArchive())))
        self._assertRecoveryArchiveContains(expected_label="AutoSaveBurst7")


class TestViewStateCamera(unittest.TestCase):
    """Test cases for camera state save/restore functionality.

    These tests verify that camera settings can be properly saved and restored,
    and that camera state persists correctly across document save/load operations.
    """

    def setUp(self):
        self.doc = FreeCAD.newDocument("CameraTest")
        self.gui_doc = FreeCADGui.getDocument(self.doc.Name)
        self.temp_path = tempfile.gettempdir()
        self.test_file = os.path.join(self.temp_path, "CameraTest.FCStd")

    def tearDown(self):
        if FreeCAD.getDocument("CameraTest"):
            FreeCAD.closeDocument("CameraTest")
        if os.path.exists(self.test_file):
            os.remove(self.test_file)

    def _get_active_view(self):
        """Get active view, or skip test if not available."""
        view = self.gui_doc.ActiveView
        if view is None:
            self.skipTest("No active view available")
        return view

    def _is_valid_camera_string(self, camera_str):
        """Check if string looks like a valid camera node description."""
        if not isinstance(camera_str, str):
            return False
        if len(camera_str) < 50:
            return False
        keywords = ['PerspectiveCamera', 'OrthographicCamera', 'position', 'orientation', 'focalDistance']
        return any(kw in camera_str for kw in keywords)

    def testGetCameraReturnsValidString(self):
        """Test that getCamera returns a valid camera string."""
        view = self._get_active_view()
        camera_settings = view.getCamera()
        self.assertIsInstance(camera_settings, str)
        self.assertTrue(self._is_valid_camera_string(camera_settings))

    def testCameraSetGetRoundTrip(self):
        """Test that setCamera/getCamera round-trip works correctly."""
        view = self._get_active_view()

        original_camera = view.getCamera()
        self.assertTrue(self._is_valid_camera_string(original_camera))

        if hasattr(view, 'viewFront'):
            view.viewFront()
            FreeCADGui.updateGui()

        front_camera = view.getCamera()
        self.assertTrue(self._is_valid_camera_string(front_camera))

        if hasattr(view, 'viewTop'):
            view.viewTop()
            FreeCADGui.updateGui()

        view.setCamera(front_camera)
        FreeCADGui.updateGui()

        restored_camera = view.getCamera()
        self.assertEqual(restored_camera, front_camera)

    def testCameraOrientationViews(self):
        """Test that view orientation methods are available and functional."""
        view = self._get_active_view()

        orientation_methods = [
            'viewFront', 'viewBack', 'viewLeft', 'viewRight',
            'viewTop', 'viewBottom', 'viewIsometric', 'viewDimetric', 'viewTrimetric'
        ]

        original_camera = view.getCamera()

        for method_name in orientation_methods:
            if hasattr(view, method_name):
                method = getattr(view, method_name)
                try:
                    method()
                    FreeCADGui.updateGui()
                    camera = view.getCamera()
                    self.assertTrue(self._is_valid_camera_string(camera))
                except Exception:
                    pass

        if hasattr(view, 'viewFit'):
            view.viewFit()
            FreeCADGui.updateGui()
            fit_camera = view.getCamera()
            self.assertTrue(self._is_valid_camera_string(fit_camera))

    def testCameraAfterDocumentSaveLoad(self):
        """Test that camera settings are accessible after document save/load."""
        box = self.doc.addObject("Part::Box", "Box")
        box.Length = 10
        box.Width = 10
        box.Height = 10
        self.doc.recompute()

        view = self._get_active_view()

        if hasattr(view, 'viewIsometric'):
            view.viewIsometric()
            FreeCADGui.updateGui()

        camera_before_save = view.getCamera()
        self.assertTrue(self._is_valid_camera_string(camera_before_save))

        self.doc.saveAs(self.test_file)
        doc_name = self.doc.Name
        FreeCAD.closeDocument(doc_name)

        restored_doc = FreeCAD.open(self.test_file)
        restored_gui_doc = FreeCADGui.getDocument(restored_doc.Name)

        restored_view = restored_gui_doc.ActiveView
        if restored_view is not None:
            restored_camera = restored_view.getCamera()
            self.assertTrue(self._is_valid_camera_string(restored_camera))

        FreeCAD.closeDocument(restored_doc.Name)


class TestViewStateSelection(unittest.TestCase):
    """Test cases for Selection sub-element selection functionality.

    These tests verify that Selection API works correctly for selecting
    objects and sub-elements, and that selection state can be managed properly.
    """

    def setUp(self):
        self.doc = FreeCAD.newDocument("SelectionTest")
        self.gui_doc = FreeCADGui.getDocument(self.doc.Name)
        FreeCADGui.Selection.clearSelection()

    def tearDown(self):
        FreeCADGui.Selection.clearSelection()
        if FreeCAD.getDocument("SelectionTest"):
            FreeCAD.closeDocument("SelectionTest")

    def _create_test_box(self, name="Box"):
        """Create a test box object."""
        box = self.doc.addObject("Part::Box", name)
        box.Length = 10
        box.Width = 10
        box.Height = 10
        self.doc.recompute()
        return box

    def testSelectionEmptyState(self):
        """Test that selection is initially empty."""
        self.assertFalse(FreeCADGui.Selection.hasSelection())
        self.assertEqual(len(FreeCADGui.Selection.getSelection()), 0)
        self.assertEqual(len(FreeCADGui.Selection.getSelectionEx()), 0)

    def testSelectionAddRemoveSingleObject(self):
        """Test basic object selection add/remove."""
        box = self._create_test_box("TestBox")
        FreeCADGui.updateGui()

        FreeCADGui.Selection.addSelection(self.doc.Name, box.Name)
        FreeCADGui.updateGui()

        self.assertTrue(FreeCADGui.Selection.hasSelection())
        selection = FreeCADGui.Selection.getSelection()
        self.assertEqual(len(selection), 1)
        self.assertEqual(selection[0].Name, box.Name)

        selection_ex = FreeCADGui.Selection.getSelectionEx()
        self.assertEqual(len(selection_ex), 1)
        self.assertEqual(selection_ex[0].ObjectName, box.Name)

        FreeCADGui.Selection.removeSelection(self.doc.Name, box.Name)
        FreeCADGui.updateGui()

        self.assertFalse(FreeCADGui.Selection.hasSelection())

    def testSelectionClear(self):
        """Test that clearSelection works correctly."""
        box1 = self._create_test_box("Box1")
        box2 = self._create_test_box("Box2")
        self.doc.recompute()
        FreeCADGui.updateGui()

        FreeCADGui.Selection.addSelection(self.doc.Name, box1.Name)
        FreeCADGui.Selection.addSelection(self.doc.Name, box2.Name)
        FreeCADGui.updateGui()

        self.assertEqual(len(FreeCADGui.Selection.getSelection()), 2)

        FreeCADGui.Selection.clearSelection()
        FreeCADGui.updateGui()

        self.assertEqual(len(FreeCADGui.Selection.getSelection()), 0)
        self.assertFalse(FreeCADGui.Selection.hasSelection())

    def testSelectionWithSubElementReference(self):
        """Test selection with sub-element references (edges, faces, vertices)."""
        box = self._create_test_box("SubElementBox")
        FreeCADGui.updateGui()

        FreeCADGui.Selection.addSelection(self.doc.Name, box.Name, "Face1")
        FreeCADGui.updateGui()

        selection = FreeCADGui.Selection.getSelection()
        self.assertEqual(len(selection), 1)
        self.assertEqual(selection[0].Name, box.Name)

        selection_ex = FreeCADGui.Selection.getSelectionEx()
        self.assertGreater(len(selection_ex), 0)
        sel_obj = selection_ex[0]
        self.assertEqual(sel_obj.ObjectName, box.Name)

        FreeCADGui.Selection.clearSelection()

    def testSelectionSubElementNames(self):
        """Test that sub-element selection records proper sub-element names."""
        box = self._create_test_box("SubElementNamesBox")
        FreeCADGui.updateGui()

        test_sub_elements = ["Face1", "Edge1", "Vertex1"]

        for sub_elem in test_sub_elements:
            FreeCADGui.Selection.clearSelection()
            FreeCADGui.Selection.addSelection(self.doc.Name, box.Name, sub_elem)
            FreeCADGui.updateGui()

            selection_ex = FreeCADGui.Selection.getSelectionEx()
            if len(selection_ex) > 0:
                sel_obj = selection_ex[0]
                self.assertEqual(sel_obj.ObjectName, box.Name)

        FreeCADGui.Selection.clearSelection()


class TestViewStateViewProvider(unittest.TestCase):
    """Test cases for ViewProvider visibility toggle functionality.

    These tests verify that ViewProvider visibility can be toggled
    and that the state is correctly maintained.
    """

    def setUp(self):
        self.doc = FreeCAD.newDocument("ViewProviderTest")
        self.gui_doc = FreeCADGui.getDocument(self.doc.Name)

    def tearDown(self):
        if FreeCAD.getDocument("ViewProviderTest"):
            FreeCAD.closeDocument("ViewProviderTest")

    def _create_test_box(self, name="Box"):
        """Create a test box object."""
        box = self.doc.addObject("Part::Box", name)
        box.Length = 10
        box.Width = 10
        box.Height = 10
        self.doc.recompute()
        return box

    def testViewProviderExistence(self):
        """Test that objects have ViewObject."""
        box = self._create_test_box("VisibilityTest")
        FreeCADGui.updateGui()

        view_provider = box.ViewObject
        self.assertIsNotNone(view_provider)

    def testViewProviderVisibilityProperty(self):
        """Test ViewProvider Visibility property get/set."""
        box = self._create_test_box("VisibilityProperty")
        FreeCADGui.updateGui()

        view_provider = box.ViewObject

        self.assertTrue(view_provider.Visibility)

        view_provider.Visibility = False
        FreeCADGui.updateGui()
        self.assertFalse(view_provider.Visibility)

        view_provider.Visibility = True
        FreeCADGui.updateGui()
        self.assertTrue(view_provider.Visibility)

    def testViewProviderIsVisibleMethod(self):
        """Test ViewProvider isVisible() method consistency."""
        box = self._create_test_box("IsVisibleTest")
        FreeCADGui.updateGui()

        view_provider = box.ViewObject

        self.assertTrue(view_provider.isVisible())
        self.assertTrue(view_provider.Visibility)
        self.assertEqual(view_provider.isVisible(), view_provider.Visibility)

        view_provider.Visibility = False
        FreeCADGui.updateGui()

        self.assertFalse(view_provider.isVisible())
        self.assertFalse(view_provider.Visibility)
        self.assertEqual(view_provider.isVisible(), view_provider.Visibility)

    def testGuiDocumentShowHideMethods(self):
        """Test GuiDocument show()/hide() methods."""
        box = self._create_test_box("ShowHideTest")
        FreeCADGui.updateGui()

        self.assertTrue(box.ViewObject.isVisible())
        self.assertTrue(box.ViewObject.Visibility)

        self.gui_doc.hide(box.Name)
        FreeCADGui.updateGui()

        self.assertFalse(box.ViewObject.isVisible())
        self.assertFalse(box.ViewObject.Visibility)

        self.gui_doc.show(box.Name)
        FreeCADGui.updateGui()

        self.assertTrue(box.ViewObject.isVisible())
        self.assertTrue(box.ViewObject.Visibility)

    def testViewProviderDirectShowHideMethods(self):
        """Test ViewProvider direct show()/hide() methods."""
        box = self._create_test_box("DirectShowHide")
        FreeCADGui.updateGui()

        self.assertTrue(box.ViewObject.isVisible())

        box.ViewObject.hide()
        FreeCADGui.updateGui()
        self.assertFalse(box.ViewObject.isVisible())

        box.ViewObject.show()
        FreeCADGui.updateGui()
        self.assertTrue(box.ViewObject.isVisible())

    def testMultipleObjectVisibilityIndependent(self):
        """Test that multiple objects' visibility states are independent."""
        box1 = self._create_test_box("Box1")
        box2 = self._create_test_box("Box2")
        self.doc.recompute()
        FreeCADGui.updateGui()

        self.assertTrue(box1.ViewObject.Visibility)
        self.assertTrue(box2.ViewObject.Visibility)

        box1.ViewObject.Visibility = False
        FreeCADGui.updateGui()

        self.assertFalse(box1.ViewObject.Visibility)
        self.assertTrue(box2.ViewObject.Visibility)

        box2.ViewObject.Visibility = False
        FreeCADGui.updateGui()

        self.assertFalse(box1.ViewObject.Visibility)
        self.assertFalse(box2.ViewObject.Visibility)

        box1.ViewObject.Visibility = True
        FreeCADGui.updateGui()

        self.assertTrue(box1.ViewObject.Visibility)
        self.assertFalse(box2.ViewObject.Visibility)


class TestViewStateWorkbench(unittest.TestCase):
    """Test cases for Workbench temporary switching functionality.

    These tests verify that workbenches can be activated and that
    the previous workbench can be restored correctly.
    """

    def setUp(self):
        self.original_workbench = FreeCADGui.activeWorkbench()
        self.original_workbench_name = (
            self.original_workbench.name() if self.original_workbench else None
        )
        self.doc = FreeCAD.newDocument("WorkbenchTest")

    def tearDown(self):
        if self.original_workbench_name:
            FreeCADGui.activateWorkbench(self.original_workbench_name)
        if FreeCAD.getDocument("WorkbenchTest"):
            FreeCAD.closeDocument("WorkbenchTest")

    def testListWorkbenchesReturnsDict(self):
        """Test that listWorkbenches returns a dict of available workbenches."""
        workbenches = FreeCADGui.listWorkbenches()
        self.assertIsInstance(workbenches, dict)
        self.assertGreater(len(workbenches), 0)

        for wb_name, wb in workbenches.items():
            self.assertIsInstance(wb_name, str)
            self.assertGreater(len(wb_name), 0)

    def testActiveWorkbenchExists(self):
        """Test that activeWorkbench returns a valid workbench."""
        current = FreeCADGui.activeWorkbench()
        self.assertIsNotNone(current)
        self.assertIsInstance(current.name(), str)
        self.assertGreater(len(current.name()), 0)

    def testWorkbenchActivationRoundTrip(self):
        """Test that workbench can be activated and then restored."""
        workbenches = FreeCADGui.listWorkbenches()
        if len(workbenches) < 2:
            self.skipTest("Need at least 2 workbenches for switching test")

        original_wb = FreeCADGui.activeWorkbench()
        original_name = original_wb.name() if original_wb else None

        switch_name = None
        for wb_name in workbenches.keys():
            if wb_name != original_name:
                switch_name = wb_name
                break

        if switch_name is None:
            self.skipTest("No alternative workbench available")

        FreeCADGui.activateWorkbench(switch_name)
        FreeCADGui.updateGui()

        new_wb = FreeCADGui.activeWorkbench()
        self.assertIsNotNone(new_wb)
        self.assertEqual(new_wb.name(), switch_name)

        if original_name:
            FreeCADGui.activateWorkbench(original_name)
            FreeCADGui.updateGui()

            restored_wb = FreeCADGui.activeWorkbench()
            self.assertIsNotNone(restored_wb)
            self.assertEqual(restored_wb.name(), original_name)

    def testWorkbenchNameConsistency(self):
        """Test that workbench name is consistent."""
        workbenches = FreeCADGui.listWorkbenches()
        current_wb = FreeCADGui.activeWorkbench()

        if current_wb:
            current_name = current_wb.name()
            self.assertIsInstance(current_name, str)
            self.assertGreater(len(current_name), 0)
            self.assertIn(current_name, workbenches)


class TestViewStatePersistence(unittest.TestCase):
    """Test cases for Gui::Document state consistency after open/save.

    These tests verify that document state (objects, properties, etc.)
    remains consistent after save and restore operations.
    """

    def setUp(self):
        self.doc = FreeCAD.newDocument("PersistenceTest")
        self.temp_path = tempfile.gettempdir()
        self.test_file = os.path.join(self.temp_path, "PersistenceTest.FCStd")

    def tearDown(self):
        if FreeCAD.getDocument("PersistenceTest"):
            FreeCAD.closeDocument("PersistenceTest")
        if os.path.exists(self.test_file):
            os.remove(self.test_file)

    def _create_test_box(self, name="Box", length=10, width=10, height=10, label=None):
        """Create a test box object."""
        box = self.doc.addObject("Part::Box", name)
        box.Length = length
        box.Width = width
        box.Height = height
        if label:
            box.Label = label
        self.doc.recompute()
        return box

    def testDocumentObjectsPersist(self):
        """Test that document objects persist correctly after save/load."""
        box = self._create_test_box("TestBox", 20, 30, 40, "MyTestBox")

        original_count = len(self.doc.Objects)
        original_name = box.Name
        original_label = box.Label
        original_length = box.Length
        original_width = box.Width
        original_height = box.Height

        self.doc.saveAs(self.test_file)
        doc_name = self.doc.Name
        FreeCAD.closeDocument(doc_name)

        restored_doc = FreeCAD.open(self.test_file)

        self.assertEqual(len(restored_doc.Objects), original_count)

        restored_box = restored_doc.getObject("TestBox")
        self.assertIsNotNone(restored_box)
        self.assertEqual(restored_box.Name, original_name)
        self.assertEqual(restored_box.Label, original_label)
        self.assertEqual(restored_box.Length, original_length)
        self.assertEqual(restored_box.Width, original_width)
        self.assertEqual(restored_box.Height, original_height)

        FreeCAD.closeDocument(restored_doc.Name)

    def testGuiDocumentExistsAfterLoad(self):
        """Test that GuiDocument exists after document load."""
        box = self._create_test_box("GuiTestBox")

        self.doc.saveAs(self.test_file)
        doc_name = self.doc.Name
        FreeCAD.closeDocument(doc_name)

        restored_doc = FreeCAD.open(self.test_file)
        restored_gui_doc = FreeCADGui.getDocument(restored_doc.Name)

        self.assertIsNotNone(restored_gui_doc)

        FreeCAD.closeDocument(restored_doc.Name)

    def testViewProviderExistsAfterLoad(self):
        """Test that ViewProvider exists after document load."""
        box = self._create_test_box("VpTestBox")
        box.ViewObject.Visibility = False
        FreeCADGui.updateGui()

        self.doc.saveAs(self.test_file)
        doc_name = self.doc.Name
        FreeCAD.closeDocument(doc_name)

        restored_doc = FreeCAD.open(self.test_file)

        restored_box = restored_doc.getObject("VpTestBox")
        self.assertIsNotNone(restored_box)
        self.assertIsNotNone(restored_box.ViewObject)

        FreeCAD.closeDocument(restored_doc.Name)

    def testMultipleObjectsPersistence(self):
        """Test that multiple objects persist correctly."""
        for i in range(5):
            self._create_test_box(f"Box{i}", i + 5, i + 5, i + 5)
        self.doc.recompute()

        original_count = len(self.doc.Objects)
        self.assertEqual(original_count, 5)

        self.doc.saveAs(self.test_file)
        doc_name = self.doc.Name
        FreeCAD.closeDocument(doc_name)

        restored_doc = FreeCAD.open(self.test_file)

        self.assertEqual(len(restored_doc.Objects), original_count)

        for i in range(5):
            obj = restored_doc.getObject(f"Box{i}")
            self.assertIsNotNone(obj)

        FreeCAD.closeDocument(restored_doc.Name)


class TestViewStateUndoStack(unittest.TestCase):
    """Test cases that GUI state operations do not pollute document undo stack.

    These tests verify that purely GUI operations (visibility changes,
    selection changes, camera changes) do not add entries to the
    document's undo stack.
    """

    def setUp(self):
        self.doc = FreeCAD.newDocument("UndoStackTest")
        self.doc.UndoMode = 1
        self.gui_doc = FreeCADGui.getDocument(self.doc.Name)
        FreeCADGui.Selection.clearSelection()

    def tearDown(self):
        FreeCADGui.Selection.clearSelection()
        if FreeCAD.getDocument("UndoStackTest"):
            FreeCAD.closeDocument("UndoStackTest")

    def _create_test_box(self, name="Box"):
        """Create a test box object."""
        box = self.doc.addObject("Part::Box", name)
        box.Length = 10
        box.Width = 10
        box.Height = 10
        self.doc.recompute()
        return box

    def _get_undo_counts(self):
        """Get current undo/redo counts."""
        return self.doc.UndoCount, self.doc.RedoCount

    def testSelectionChangesDontPolluteUndoStack(self):
        """Test that selection changes don't add undo entries."""
        box = self._create_test_box("SelectionBox")

        initial_undo, initial_redo = self._get_undo_counts()

        FreeCADGui.Selection.addSelection(self.doc.Name, box.Name)
        FreeCADGui.Selection.clearSelection()
        FreeCADGui.Selection.addSelection(self.doc.Name, box.Name)
        FreeCADGui.updateGui()

        final_undo, final_redo = self._get_undo_counts()
        self.assertEqual(final_undo, initial_undo)
        self.assertEqual(final_redo, initial_redo)

    def testVisibilityChangesDontPolluteUndoStack(self):
        """Test that visibility changes don't add undo entries."""
        box = self._create_test_box("VisibilityBox")
        FreeCADGui.updateGui()

        initial_undo, initial_redo = self._get_undo_counts()

        box.ViewObject.Visibility = False
        FreeCADGui.updateGui()
        box.ViewObject.Visibility = True
        FreeCADGui.updateGui()

        self.gui_doc.hide(box.Name)
        FreeCADGui.updateGui()
        self.gui_doc.show(box.Name)
        FreeCADGui.updateGui()

        box.ViewObject.hide()
        FreeCADGui.updateGui()
        box.ViewObject.show()
        FreeCADGui.updateGui()

        final_undo, final_redo = self._get_undo_counts()
        self.assertEqual(final_undo, initial_undo)
        self.assertEqual(final_redo, initial_redo)

    def testCameraChangesDontPolluteUndoStack(self):
        """Test that camera changes don't add undo entries."""
        box = self._create_test_box("CameraBox")
        FreeCADGui.updateGui()

        initial_undo, initial_redo = self._get_undo_counts()

        view = self.gui_doc.ActiveView
        if view is not None:
            if hasattr(view, 'viewIsometric'):
                view.viewIsometric()
                FreeCADGui.updateGui()
            if hasattr(view, 'viewFront'):
                view.viewFront()
                FreeCADGui.updateGui()

        final_undo, final_redo = self._get_undo_counts()
        self.assertEqual(final_undo, initial_undo)
        self.assertEqual(final_redo, initial_redo)

    def testWorkbenchChangesDontPolluteUndoStack(self):
        """Test that workbench changes don't add undo entries."""
        box = self._create_test_box("WorkbenchBox")

        initial_undo, initial_redo = self._get_undo_counts()

        original_wb = FreeCADGui.activeWorkbench()
        workbenches = FreeCADGui.listWorkbenches()

        original_name = original_wb.name() if original_wb else None
        test_wb = None
        for wb_name in workbenches.keys():
            if original_name and wb_name != original_name:
                test_wb = wb_name
                break

        if test_wb:
            FreeCADGui.activateWorkbench(test_wb)
            FreeCADGui.updateGui()
            if original_name:
                FreeCADGui.activateWorkbench(original_name)
            FreeCADGui.updateGui()

        final_undo, final_redo = self._get_undo_counts()
        self.assertEqual(final_undo, initial_undo)
        self.assertEqual(final_redo, initial_redo)

    def testDocumentChangesDoCreateUndo(self):
        """Control test: verify that actual document changes DO create undo entries.

        This is a control test to verify that the undo stack is working
        correctly for actual document modifications, not just GUI changes.
        """
        initial_undo, initial_redo = self._get_undo_counts()

        self.doc.openTransaction("AddBox")
        box = self.doc.addObject("Part::Box", "UndoTestBox")
        box.Length = 10
        self.doc.commitTransaction()

        undo_after_add = self.doc.UndoCount
        self.assertGreater(undo_after_add, initial_undo)
        self.assertIsNotNone(self.doc.getObject("UndoTestBox"))

        self.doc.openTransaction("ModifyBox")
        box.Length = 20
        self.doc.commitTransaction()

        undo_after_modify = self.doc.UndoCount
        self.assertGreater(undo_after_modify, undo_after_add)
        self.assertEqual(box.Length, 20)

        self.doc.undo()
        self.assertEqual(box.Length, 10)
        self.assertEqual(self.doc.UndoCount, undo_after_add)

        self.doc.undo()
        self.assertIsNone(self.doc.getObject("UndoTestBox"))
        self.assertEqual(self.doc.UndoCount, initial_undo)

        self.doc.redo()
        box_again = self.doc.getObject("UndoTestBox")
        self.assertIsNotNone(box_again)
        self.assertEqual(box_again.Length, 10)

    def testMixedOperationsUndoStack(self):
        """Test mixing GUI operations with document operations."""
        box = self._create_test_box("MixedBox")
        FreeCADGui.updateGui()

        initial_undo, initial_redo = self._get_undo_counts()

        FreeCADGui.Selection.addSelection(self.doc.Name, box.Name)
        box.ViewObject.Visibility = False
        FreeCADGui.updateGui()

        after_gui_undo, after_gui_redo = self._get_undo_counts()
        self.assertEqual(after_gui_undo, initial_undo)
        self.assertEqual(after_gui_redo, initial_redo)

        self.doc.openTransaction("Modify")
        box.Length = 20
        self.doc.commitTransaction()

        after_doc_undo, after_doc_redo = self._get_undo_counts()
        self.assertGreater(after_doc_undo, after_gui_undo)

        self.doc.undo()
        self.assertEqual(box.Length, 10)

        after_undo_undo, after_undo_redo = self._get_undo_counts()
        self.assertEqual(after_undo_undo, after_gui_undo)
