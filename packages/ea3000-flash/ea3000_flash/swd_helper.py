# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""SWD helpers for Gen3 embedded-flash programming."""

from __future__ import annotations

IMAGE_FILENAME = 0
IMAGE_CONTENT = 1
IMAGE_START_ADDR = 2


class Memory:
    def __init__(self, swd) -> None:
        self._swd = swd

    def write(self, data: bytes, start_addr: int, verify: bool = True) -> bool:
        write_rc = self._swd.write_block(start_addr, len(data), data)
        if write_rc < 0:
            print(f"SWD write failed at {start_addr:08x} (J-Link error {write_rc})")
            return False
        if not verify:
            return True
        read_rc, read_back = self._swd.read_block(start_addr, len(data))
        if read_rc < 0:
            print(f"SWD read-back failed at {start_addr:08x} (J-Link error {read_rc})")
            return False
        if read_back != data:
            print(f"SWD verify mismatch at {start_addr:08x}")
            return False
        return True

    def read(self, length: int, start_addr: int) -> bytes | None:
        read_rc, data = self._swd.read_block(start_addr, length)
        if read_rc < 0:
            return None
        return data

    def verify(self, data: bytes, start_addr: int) -> bool:
        read_back = self.read(len(data), start_addr)
        return read_back is not None and read_back == data


class Hook:
    def __init__(self, swd, param_addr: int) -> None:
        self._swd = swd
        self._param_addr = param_addr

    def run(self, hook_params: list[int], reset_not_step: bool = True) -> bool:
        for index, hook_param in enumerate(hook_params):
            self._swd.WriteU32(self._param_addr + (4 * index), hook_param)

        if reset_not_step:
            self._swd.Reset()
        else:
            if hasattr(self._swd.target, "read_core_register"):
                pc = self._swd.target.read_core_register("pc")
                # pyOCD read_memory() transfer_size is in bits (16 = halfword).
                instruction = self._swd.target.read_memory(pc, 16)
                if instruction == self._swd.BKPT_INSTR:
                    self._swd.target.write_core_register("pc", pc + 2)
                else:
                    self._swd.Step()
            else:
                self._swd.Step()

        self._swd.Go()
        if hasattr(self._swd, "wait_for_halt"):
            return self._swd.wait_for_halt(7.0)
        return self._swd.WaitForHalt(7000) == 1


class Flash:
    REQUIRES_ERASE_BEFORE_WRITE = True
    HOOK_VALUE = None
    READ = 1
    WRITE = 2
    ERASE = 3
    POWER_UP = 4
    POWER_DOWN = 5

    def __init__(self, memory: Memory, hook: Hook, buffer_addr: int) -> None:
        self._memory = memory
        self._hook = hook
        self._buffer_addr = buffer_addr

    def power_up(self) -> bool:
        return self._hook.run([self.HOOK_VALUE, self.POWER_UP], False)

    def write(self, data: bytes, start_addr: int = 0) -> bool:
        if not self._memory.write(data, self._buffer_addr):
            return False
        if not self._hook.run(
            [self.HOOK_VALUE, self.WRITE, len(data), self._buffer_addr, start_addr], False
        ):
            return False
        data_check = self.read(len(data), start_addr)
        return data_check == data

    def read(self, length: int, start_addr: int = 0) -> bytes | None:
        if not self._hook.run(
            [self.HOOK_VALUE, self.READ, length, start_addr, self._buffer_addr], False
        ):
            return None
        return self._memory.read(length, self._buffer_addr)


class EFlash(Flash):
    HOOK_VALUE = 0x80000002
    PAGE_ERASE = 1
    PAGE_SIZE = 2048

    def erase(self, addr: int, size: int) -> bool:
        index = 0
        while index < size:
            if not self._hook.run(
                [self.HOOK_VALUE, Flash.ERASE, self.PAGE_ERASE, addr + index], False
            ):
                return False
            index += self.PAGE_SIZE
        return True


def load_to_ram(ram_image: bytes, memory: Memory, start_addr: int = 0) -> bool:
    print("Writing ram image (or ram bootloader)")
    if not memory.write(ram_image, start_addr):
        print("Failed to write ram image (or ram bootloader)")
        print("Please make sure device and PC are connected over SWD")
        return False
    return True


def start_hook(hook: Hook, value: int) -> bool:
    print("Starting hook")
    if not hook.run([value]):
        print("Failed to start hook. Please contact package maintainer")
        return False
    return True


def program_images(images: list[tuple], device: EFlash) -> bool:
    print("Powering device")
    if not device.power_up():
        print("Failed to power device. Check if device is being powered")
        return False

    if device.REQUIRES_ERASE_BEFORE_WRITE:
        for image in images:
            addr = image[IMAGE_START_ADDR]
            block_size = len(image[IMAGE_CONTENT])
            print(f"Erasing {block_size} bytes from {addr:08x}")
            if not device.erase(addr, block_size):
                print("Failed to erase device")
                return False

    for image in images:
        print(
            f"Writing and verifying image {image[IMAGE_FILENAME]} "
            f"[{len(image[IMAGE_CONTENT])} bytes] to {image[IMAGE_START_ADDR]:08x}"
        )
        if not device.write(image[IMAGE_CONTENT], image[IMAGE_START_ADDR]):
            print("Failed to write image. Please attempt a retry")
            return False

    return True


def load_image(path: str, address: int = 0) -> tuple[str, bytes, int]:
    with open(path, "rb") as handle:
        image = handle.read()
    return path, image, address
