# DShanPI A1 CM5 OV13850

CSI0, CSI1 and CSI3 use the existing two-lane OV13850 graphs on the CM5. The default service reads indoor.json through a private bind mount. Portrait capture temporarily switches the ISP service to portrait.json and restores the normal service and 2112 × 1568 preview before returning. The capture binary package is built by dshanpi-build/packages/cm5-ov13850.

Run `dshanpi-capture --list` to discover mainpaths. Use `dshanpi-capture CSI0 photo.jpg` for preview, `dshanpi-capture --full CSI1 native.jpg` for a single native frame, and `dshanpi-capture --portrait CSI3 portrait.jpg` for a five-frame native portrait. Reboot once after a package installation or removal. GNOME stays running when idle on AC and battery; manual suspend remains available.

The complete test guide and GStreamer example are in docs/dshanpi-a1-cm5/ov13850-capture.md in ArmBianOS.
