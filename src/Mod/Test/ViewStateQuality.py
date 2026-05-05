# SPDX-License-Identifier: LGPL-2.1-or-later

import FreeCAD
import FreeCADGui
import unittest


class ViewStateQualityTest(unittest.TestCase):
    """GUI视图状态质量测试

    覆盖:
    - 相机保存恢复
    - ViewProvider 可见性
    - Workbench 切换
    - 撤销栈保护
    - Selection 子元素
    """

    def setUp(self):
        self.doc = FreeCAD.newDocument("ViewStateQualityTest")
        self.guidoc = FreeCADGui.getDocument(self.doc)

    def tearDown(self):
        FreeCAD.closeDocument(self.doc.Name)

    def test_camera_settings_persistence(self):
        """测试相机设置保存恢复"""
        initial_camera = self.guidoc.Camera

        test_camera = """PerspectiveCamera {
  viewportMapping ADJUST_CAMERA
  position 0 0 100
  orientation 0 0 1  0
  nearDistance 85.857864
  farDistance 114.14214
  focalDistance 100
  heightAngle 0.78539819
}"""

        self.guidoc.Camera = test_camera
        current_camera = self.guidoc.Camera

        self.assertEqual(current_camera.strip(), test_camera.strip())

        self.guidoc.Camera = initial_camera
        restored_camera = self.guidoc.Camera
        self.assertEqual(restored_camera.strip(), initial_camera.strip())

    def test_viewprovider_visibility(self):
        """测试 ViewProvider 可见性控制"""
        obj = self.doc.addObject("App::FeaturePython", "VisibilityTest")

        self.assertTrue(obj.ViewObject.Visibility)

        obj.ViewObject.Visibility = False
        self.assertFalse(obj.ViewObject.Visibility)

        obj.ViewObject.Visibility = True
        self.assertTrue(obj.ViewObject.Visibility)

    def test_viewprovider_show_hide(self):
        """测试 ViewProvider show/hide 方法"""
        obj = self.doc.addObject("App::FeaturePython", "ShowHideTest")

        self.assertTrue(self.guidoc.isShow("ShowHideTest"))

        self.guidoc.setHide("ShowHideTest")
        self.assertFalse(self.guidoc.isShow("ShowHideTest"))

        self.guidoc.setShow("ShowHideTest")
        self.assertTrue(self.guidoc.isShow("ShowHideTest"))

    def test_workbench_switch(self):
        """测试 Workbench 切换"""
        initial_wb = FreeCADGui.activeWorkbench()

        wbs = FreeCADGui.listWorkbenches()
        self.assertGreater(len(wbs), 0)

        test_wb_name = None
        for wb_name in wbs:
            if wb_name != initial_wb.name():
                test_wb_name = wb_name
                break

        if test_wb_name:
            FreeCADGui.activateWorkbench(test_wb_name)
            current_wb = FreeCADGui.activeWorkbench()
            self.assertEqual(current_wb.name(), test_wb_name)

        FreeCADGui.activateWorkbench(initial_wb.name())
        final_wb = FreeCADGui.activeWorkbench()
        self.assertEqual(final_wb.name(), initial_wb.name())

    def test_workbench_name_persistence(self):
        """测试 Workbench 名称持久化（文档层面）"""
        initial_wb = self.guidoc.Workbench

        test_wb = "PartDesignWorkbench"
        self.guidoc.Workbench = test_wb
        self.assertEqual(self.guidoc.Workbench, test_wb)

        self.guidoc.Workbench = initial_wb
        self.assertEqual(self.guidoc.Workbench, initial_wb)

    def test_selection_sub_elements(self):
        """测试 Selection 子元素处理"""
        obj = self.doc.addObject("App::FeaturePython", "SelTest")
        self.doc.recompute()

        FreeCADGui.Selection.clearSelection()
        self.assertEqual(len(FreeCADGui.Selection.getSelection()), 0)

        FreeCADGui.Selection.addSelection(obj, "Vertex1")
        selection = FreeCADGui.Selection.getSelectionEx()
        self.assertEqual(len(selection), 1)
        self.assertEqual(selection[0].Object, obj)

        FreeCADGui.Selection.addSelection(obj, "Edge1")
        selection = FreeCADGui.Selection.getSelectionEx()

        FreeCADGui.Selection.removeSelection(obj, "Vertex1")

        FreeCADGui.Selection.clearSelection()
        self.assertEqual(len(FreeCADGui.Selection.getSelection()), 0)

    def test_selection_does_not_pollute_undo_stack(self):
        """测试选择操作不污染撤销栈"""
        obj = self.doc.addObject("App::FeaturePython", "UndoSelTest")
        self.doc.recompute()

        initial_undo = self.doc.UndoCount
        initial_redo = self.doc.RedoCount

        FreeCADGui.Selection.clearSelection()
        FreeCADGui.Selection.addSelection(obj, "Vertex1")
        FreeCADGui.Selection.addSelection(obj, "Edge1")
        FreeCADGui.Selection.addSelection(obj, "Face1")

        self.assertEqual(self.doc.UndoCount, initial_undo)
        self.assertEqual(self.doc.RedoCount, initial_redo)

        FreeCADGui.Selection.removeSelection(obj, "Vertex1")

        self.assertEqual(self.doc.UndoCount, initial_undo)
        self.assertEqual(self.doc.RedoCount, initial_redo)

        FreeCADGui.Selection.clearSelection()

        self.assertEqual(self.doc.UndoCount, initial_undo)
        self.assertEqual(self.doc.RedoCount, initial_redo)

    def test_visibility_does_not_pollute_undo_stack(self):
        """测试可见性操作不污染撤销栈"""
        obj = self.doc.addObject("App::FeaturePython", "UndoVisTest")
        self.doc.recompute()

        initial_undo = self.doc.UndoCount
        initial_redo = self.doc.RedoCount

        obj.ViewObject.Visibility = False
        self.assertEqual(self.doc.UndoCount, initial_undo)
        self.assertEqual(self.doc.RedoCount, initial_redo)

        obj.ViewObject.Visibility = True
        self.assertEqual(self.doc.UndoCount, initial_undo)
        self.assertEqual(self.doc.RedoCount, initial_redo)

    def test_default_gui_behavior(self):
        """测试默认 GUI 行为一致性"""
        self.assertIsNotNone(self.guidoc)
        self.assertEqual(self.guidoc.Document, self.doc)

        FreeCADGui.Selection.clearSelection()
        self.assertEqual(len(FreeCADGui.Selection.getSelection()), 0)

    def test_document_state_consistency(self):
        """测试文档状态一致性"""
        obj1 = self.doc.addObject("App::FeaturePython", "Object1")
        obj2 = self.doc.addObject("App::FeaturePython", "Object2")
        self.doc.recompute()

        initial_camera = self.guidoc.Camera

        obj1.ViewObject.Visibility = False
        FreeCADGui.Selection.addSelection(obj2, "Vertex1")

        self.assertFalse(obj1.ViewObject.Visibility)
        self.assertTrue(obj2.ViewObject.Visibility)
        self.assertEqual(len(FreeCADGui.Selection.getSelection()), 1)

        FreeCADGui.Selection.clearSelection()
        obj1.ViewObject.Visibility = True

        self.assertTrue(obj1.ViewObject.Visibility)
        self.assertEqual(len(FreeCADGui.Selection.getSelection()), 0)

        final_camera = self.guidoc.Camera
        self.assertEqual(final_camera.strip(), initial_camera.strip())
