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
import tempfile
import threading
import time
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


class TestGuiDocumentViewState(unittest.TestCase):
    def setUp(self):
        self.doc = FreeCAD.newDocument("ViewStateTest")
        self.gui_doc = FreeCADGui.getDocument(self.doc.Name)
        self.temp_file = os.path.join(tempfile.gettempdir(), "ViewStateTest.FCStd")

    def tearDown(self):
        if FreeCAD.getDocument("ViewStateTest"):
            FreeCAD.closeDocument("ViewStateTest")
        if os.path.exists(self.temp_file):
            os.remove(self.temp_file)

    def _save_and_reopen(self):
        self.doc.saveAs(self.temp_file)
        doc_name = self.doc.Name
        FreeCAD.closeDocument(doc_name)
        self.doc = FreeCAD.open(self.temp_file)
        self.gui_doc = FreeCADGui.getDocument(self.doc.Name)
        return self.doc, self.gui_doc

    def testCameraSettingsPersistence(self):
        obj = self.doc.addObject("Part::Box", "Box")
        self.doc.recompute()
        FreeCADGui.updateGui()

        active_view = self.gui_doc.ActiveView
        self.assertIsNotNone(active_view, "ActiveView should not be None")

        try:
            original_camera = active_view.getCamera()
            self.assertIsNotNone(original_camera, "getCamera() should return a value")
            self.assertIsInstance(original_camera, str, "Camera should be a string")
            self.assertGreater(len(original_camera), 0, "Camera string should not be empty")
        except Exception as e:
            self.fail(f"Failed to get camera settings: {e}")

        try:
            self.doc.saveAs(self.temp_file)
            FreeCAD.closeDocument(self.doc.Name)
            self.doc = FreeCAD.open(self.temp_file)
            self.gui_doc = FreeCADGui.getDocument(self.doc.Name)
            FreeCADGui.updateGui()

            restored_view = self.gui_doc.ActiveView
            self.assertIsNotNone(restored_view, "Restored ActiveView should not be None")

            restored_camera = restored_view.getCamera()
            self.assertIsNotNone(restored_camera, "Restored camera should not be None")
            self.assertIsInstance(restored_camera, str, "Restored camera should be a string")

        except Exception as e:
            self.fail(f"Camera persistence test failed: {e}")

    def testViewProviderVisibilityPersistence(self):
        obj = self.doc.addObject("Part::Box", "VisibilityBox")
        self.doc.recompute()
        FreeCADGui.updateGui()

        self.assertIsNotNone(obj.ViewObject, "ViewObject should not be None")

        obj.ViewObject.Visibility = False
        self.assertFalse(obj.ViewObject.Visibility, "Visibility should be False after setting to False")

        self.doc.saveAs(self.temp_file)
        FreeCAD.closeDocument(self.doc.Name)
        self.doc = FreeCAD.open(self.temp_file)
        FreeCADGui.updateGui()

        restored_obj = self.doc.getObject("VisibilityBox")
        self.assertIsNotNone(restored_obj, "Restored object should not be None")
        self.assertIsNotNone(restored_obj.ViewObject, "Restored ViewObject should not be None")

        self.assertFalse(
            restored_obj.ViewObject.Visibility,
            f"Visibility should be False after restore, but got {restored_obj.ViewObject.Visibility}"
        )

        restored_obj.ViewObject.Visibility = True
        self.assertTrue(restored_obj.ViewObject.Visibility, "Visibility should be True after setting to True")

    def testViewProviderVisibilityToggle(self):
        obj = self.doc.addObject("Part::Sphere", "VisibilitySphere")
        self.doc.recompute()
        FreeCADGui.updateGui()

        self.assertTrue(obj.ViewObject.Visibility, "Initial visibility should be True")

        obj.ViewObject.Visibility = False
        self.assertFalse(obj.ViewObject.Visibility, "Visibility should be False")

        obj.ViewObject.Visibility = True
        self.assertTrue(obj.ViewObject.Visibility, "Visibility should be True again")

        for _ in range(3):
            current = obj.ViewObject.Visibility
            obj.ViewObject.Visibility = not current
            self.assertEqual(
                obj.ViewObject.Visibility,
                not current,
                f"Visibility toggle failed: expected {not current}, got {obj.ViewObject.Visibility}"
            )

    def testSelectionBasics(self):
        obj1 = self.doc.addObject("Part::Cylinder", "SelCylinder")
        obj2 = self.doc.addObject("Part::Torus", "SelTorus")
        self.doc.recompute()
        FreeCADGui.updateGui()

        FreeCADGui.Selection.clearSelection()
        self.assertEqual(
            len(FreeCADGui.Selection.getSelection()),
            0,
            "Selection should be empty after clearSelection"
        )

        FreeCADGui.Selection.addSelection(self.doc.Name, obj1.Name)
        selection = FreeCADGui.Selection.getSelection()
        self.assertEqual(len(selection), 1, "Should have exactly 1 object selected")
        self.assertEqual(selection[0].Name, obj1.Name, "Selected object name mismatch")

        FreeCADGui.Selection.addSelection(self.doc.Name, obj2.Name)
        selection = FreeCADGui.Selection.getSelection()
        self.assertEqual(len(selection), 2, "Should have exactly 2 objects selected")

        FreeCADGui.Selection.clearSelection()
        self.assertEqual(len(FreeCADGui.Selection.getSelection()), 0, "Selection should be empty again")

    def testWorkbenchDocumentAssociation(self):
        original_wb = FreeCADGui.activeWorkbench().name()

        self.doc.addObject("Part::Box", "WbBox")
        self.doc.recompute()
        FreeCADGui.updateGui()

        try:
            self.gui_doc.setWorkbench("PartWorkbench")
            saved_wb = self.gui_doc.workbench()
            self.assertEqual(saved_wb, "PartWorkbench", "Workbench name mismatch after setWorkbench")
        except Exception as e:
            self.fail(f"Workbench association test failed: {e}")
        finally:
            FreeCADGui.activateWorkbench(original_wb)

    def testUndoStackWithViewProvider(self):
        self.doc.UndoMode = 1

        self.doc.openTransaction("AddObject")
        obj = self.doc.addObject("Part::Box", "UndoBox")
        self.doc.commitTransaction()

        self.assertEqual(self.doc.UndoCount, 1, "Should have 1 undo action")
        self.assertIsNotNone(self.doc.getObject("UndoBox"), "Object should exist")

        initial_visibility = obj.ViewObject.Visibility

        self.doc.openTransaction("HideObject")
        obj.ViewObject.Visibility = False
        self.doc.commitTransaction()

        self.assertEqual(self.doc.UndoCount, 2, "Should have 2 undo actions")
        self.assertFalse(obj.ViewObject.Visibility, "Visibility should be False")

        self.doc.undo()

        self.assertEqual(
            obj.ViewObject.Visibility,
            initial_visibility,
            f"Visibility should be {initial_visibility} after undo"
        )

        self.doc.redo()
        self.assertFalse(obj.ViewObject.Visibility, "Visibility should be False after redo")

    def testUndoStackCountConsistency(self):
        self.doc.UndoMode = 1
        self.assertEqual(self.doc.UndoCount, 0, "Initial UndoCount should be 0")
        self.assertEqual(self.doc.RedoCount, 0, "Initial RedoCount should be 0")

        for i in range(3):
            self.doc.openTransaction(f"Add{i}")
            self.doc.addObject("App::FeaturePython", f"Obj{i}")
            self.doc.commitTransaction()

        self.assertEqual(self.doc.UndoCount, 3, "Should have 3 undo actions")
        self.assertEqual(self.doc.RedoCount, 0, "Should have 0 redo actions")

        for i in range(2):
            self.doc.undo()

        self.assertEqual(self.doc.UndoCount, 1, "Should have 1 undo action after 2 undos")
        self.assertEqual(self.doc.RedoCount, 2, "Should have 2 redo actions after 2 undos")

        self.doc.redo()
        self.assertEqual(self.doc.UndoCount, 2, "Should have 2 undo actions after 1 redo")
        self.assertEqual(self.doc.RedoCount, 1, "Should have 1 redo action after 1 redo")
