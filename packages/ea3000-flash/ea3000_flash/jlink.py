# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""ctypes wrapper for SEGGER J-Link (SWD memory access)."""

from __future__ import annotations

import ctypes

from ea3000_flash.jlink_paths import find_libjlinkarm

TIF_SWD = 1
RESET_TYPE_CONNECT_UNDER_RESET = 3

CM3_REG_R0 = 0
CM3_REG_R1 = 1
CM3_REG_R2 = 2
CM3_REG_R3 = 3
CM3_REG_R4 = 4
CM3_REG_R5 = 5
CM3_REG_R6 = 6
CM3_REG_R7 = 7
CM3_REG_R8 = 8
CM3_REG_R9 = 9
CM3_REG_R10 = 10
CM3_REG_R11 = 11
CM3_REG_R12 = 12
CM3_REG_R13 = 13
CM3_REG_R14 = 14
CM3_REG_R15 = 15


class JLinkARM:
    def __init__(self, path: str | None = None) -> None:
        self._opened = False
        lib_path = find_libjlinkarm(path)
        self.JLinkDll = ctypes.CDLL(lib_path)

        self.SelectByUSBSN = self.JLinkDll.JLINKARM_EMU_SelectByUSBSN
        self.SelectByUSBSN.argtypes = [ctypes.c_uint32]
        self.SelectByUSBSN.restype = ctypes.c_int

        self.Open = self.JLinkDll.JLINKARM_Open
        self.Open.argtypes = None
        self.Open.restype = ctypes.c_char_p

        self.Close = self.JLinkDll.JLINKARM_Close
        self.Close.argtypes = None
        self.Close.restype = None

        self.Connect = self.JLinkDll.JLINKARM_Connect
        self.Connect.argtypes = None
        self.Connect.restype = ctypes.c_int

        self.IsConnected = self.JLinkDll.JLINKARM_IsConnected
        self.IsConnected.argtypes = None
        self.IsConnected.restype = ctypes.c_char

        self.Halt = self.JLinkDll.JLINKARM_Halt
        self.Halt.argtypes = None
        self.Halt.restype = ctypes.c_char

        self.WaitForHalt = self.JLinkDll.JLINKARM_WaitForHalt
        self.WaitForHalt.argtypes = [ctypes.c_int]
        self.WaitForHalt.restype = ctypes.c_int

        self._dll_go = self.JLinkDll.JLINKARM_Go
        self._dll_go.argtypes = None
        self._dll_go.restype = None

        self._dll_step = self.JLinkDll.JLINKARM_Step
        self._dll_step.argtypes = None
        self._dll_step.restype = ctypes.c_char

        self.ExecCommand = self.JLinkDll.JLINKARM_ExecCommand
        self.ExecCommand.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int]
        self.ExecCommand.restype = ctypes.c_int
        # Scratch buffer required — passing NULL crashes some libjlinkarm builds.
        self._exec_cmd_err = ctypes.create_string_buffer(256)

        self.TIF_Select = self.JLinkDll.JLINKARM_TIF_Select
        self.TIF_Select.argtypes = [ctypes.c_int]
        self.TIF_Select.restype = ctypes.c_int

        self.SetSpeed = self.JLinkDll.JLINKARM_SetSpeed
        self.SetSpeed.argtypes = [ctypes.c_uint32]
        self.SetSpeed.restype = None

        self._dll_write_u32 = self.JLinkDll.JLINKARM_WriteU32
        self._dll_write_u32.argtypes = [ctypes.c_uint32, ctypes.c_uint32]
        self._dll_write_u32.restype = ctypes.c_int

        self.WriteMemEx = self.JLinkDll.JLINKARM_WriteMemEx
        self.WriteMemEx.argtypes = [
            ctypes.c_uint32,
            ctypes.c_uint32,
            ctypes.c_void_p,
            ctypes.c_uint,
        ]
        self.WriteMemEx.restype = ctypes.c_int

        self.ReadMemHW = self.JLinkDll.JLINKARM_ReadMemHW
        self.ReadMemHW.argtypes = [ctypes.c_uint32, ctypes.c_uint32, ctypes.c_void_p]
        self.ReadMemHW.restype = ctypes.c_int

        self.ReadMemEx = self.JLinkDll.JLINKARM_ReadMemEx
        self.ReadMemEx.argtypes = [ctypes.c_uint32, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint]
        self.ReadMemEx.restype = ctypes.c_int

        self._dll_reset = self.JLinkDll.JLINKARM_Reset
        self._dll_reset.argtypes = None
        self._dll_reset.restype = ctypes.c_int

        self.SetResetType = self.JLinkDll.JLINKARM_SetResetType
        self.SetResetType.argtypes = [ctypes.c_int]
        self.SetResetType.restype = None

    def __del__(self) -> None:
        if getattr(self, "_opened", False) and hasattr(self, "Close"):
            self.Close()

    def open_target(
        self,
        core_type: str = "device = Cortex-M0+",
        speed_khz: int = 1000,
        reset_target: bool = True,
        serial_number: int | None = None,
        halt: bool = True,
    ) -> None:
        if serial_number is not None:
            result = self.SelectByUSBSN(serial_number)
            if result < 0:
                raise RuntimeError(f'Failed to connect to J-Link serial number "{serial_number}"')

        self.Open()
        self._opened = True
        self.ExecCommand(
            core_type.encode("ascii"),
            self._exec_cmd_err,
            len(self._exec_cmd_err),
        )
        self.TIF_Select(TIF_SWD)
        self.SetSpeed(speed_khz)

        if reset_target:
            self.SetResetType(RESET_TYPE_CONNECT_UNDER_RESET)
            self.Reset()

        connect_rc = self.Connect()
        if connect_rc < 0 or not self.IsConnected():
            self.Close()
            self._opened = False
            raise RuntimeError(
                "J-Link could not connect to the EA3000 target over SWD (Connect() failed). "
                "Check: EA3000M-915-DK board power, SWD wiring (SWDIO/SWCLK/GND/RESET), USB probe "
                "attachment (WSL: usbipd attach), close SEGGER tools locking the probe, "
                "and retry with a lower speed: --swd-speed 500"
            )

        if halt:
            self.Halt()

    def close_target(self) -> None:
        if self._opened:
            self.Close()
            self._opened = False

    def read_memory(self, address: int) -> int:
        memory = ctypes.c_uint32()
        self.ReadMemHW(address, 4, ctypes.pointer(memory))
        return memory.value

    def write_memory(self, address: int, data: int) -> None:
        self._dll_write_u32(address, data)

    def write_block(self, address: int, num_bytes: int, data: bytes, access_width: int = 0) -> int:
        buffer = ctypes.c_ubyte * num_bytes
        return self.WriteMemEx(
            address, num_bytes, ctypes.pointer(buffer.from_buffer_copy(data)), access_width
        )

    def read_block(self, address: int, num_bytes: int, access_width: int = 0) -> tuple[int, bytes]:
        buffer = (ctypes.c_ubyte * num_bytes)()
        rc = self.ReadMemEx(address, num_bytes, ctypes.pointer(buffer), access_width)
        return rc, bytes(buffer)

    def WriteU32(self, address: int, data: int) -> None:
        self._dll_write_u32(address, data)

    def Reset(self) -> None:
        self._dll_reset()

    def Go(self) -> None:
        self._dll_go()

    def Step(self) -> None:
        self._dll_step()

    def set_sp_pc(self, sp: int, entry: int) -> int:
        write_reg = self.JLinkDll.JLINKARM_WriteReg
        write_reg.argtypes = [ctypes.c_int, ctypes.c_uint32]
        write_reg.restype = ctypes.c_int
        if write_reg(CM3_REG_R13, sp & 0xFFFFFFFF) < 0:
            return -1
        if write_reg(CM3_REG_R15, entry & 0xFFFFFFFF) < 0:
            return -1
        return 0
