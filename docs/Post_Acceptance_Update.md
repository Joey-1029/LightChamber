
## 验收后整合记录

刘欣在 student-a/continuous-rotation 的 ce03b9e 提交已整合。按住A/D连续旋转18°/秒，Shift微调2°/秒，松开即停；相切命中，玻璃沿边与擦顶点不误切换介质。Linux窗口新增libx11-dev依赖并使用X11桌面。
本轮Windows/MinGW重新编译执行optics_tests、levels_tests、spectrum_tests全部通过；Ubuntu已在build-continuous重新编译，四项测试全部通过。实机记录覆盖三关通关、角度显示、光谱模式和末关循环。原四项Ubuntu通过记录对应验收前ad9eaae。Demo.mp4保留验收时画面，操作方式以新版Run_Guide为准。

第一关镜面中点不变时，命中闭区间约42.8494°至47.1506°，边界相切计入。圆心到有限光路线段的距离参与判定，墙后延长线不计入。玻璃临界角允许切向折射，略超临界角全反射。
保留旧视频作为验收记录，未伪造新版演示截图或Ubuntu测试记录。

实机验证截图见 docs/ubuntu-validation。
