# Third-party notices

DualKey's own code and documents are under the [MIT License](LICENSE). The files below are not: they keep their original licences and copyright notices.

| Files | Origin | Licence |
|---|---|---|
| `firmware/Drivers/STM32F1xx_HAL_Driver/` | STMicroelectronics, stm32f1xx_hal_driver v1.1.9 | BSD-3-Clause, [text](firmware/Drivers/STM32F1xx_HAL_Driver/LICENSE.md) |
| `firmware/Drivers/CMSIS/Device/ST/STM32F1xx/` | STMicroelectronics, cmsis_device_f1 v4.3.5 | Apache-2.0, [text](firmware/Drivers/CMSIS/Device/ST/STM32F1xx/LICENSE.md) |
| `firmware/Drivers/CMSIS/Include/` | Arm Limited, cmsis_core v5.9.0 | Apache-2.0, [text](firmware/Drivers/CMSIS/LICENSE.md) |
| `firmware/Core/Inc/stm32f1xx_hal_conf.h` | STMicroelectronics HAL template, module list edited for DualKey | BSD-3-Clause, [text](firmware/Drivers/STM32F1xx_HAL_Driver/LICENSE.md) |
| `firmware/Core/Src/system_stm32f1xx.c` | STMicroelectronics, cmsis_device_f1 | Apache-2.0, [text](firmware/Drivers/CMSIS/Device/ST/STM32F1xx/LICENSE.md) |
| `firmware/startup/startup_stm32f103xb.s` | STMicroelectronics, cmsis_device_f1 | Apache-2.0, [text](firmware/Drivers/CMSIS/Device/ST/STM32F1xx/LICENSE.md) |

The last three files refer to "the LICENSE file in the root directory of this software component". That means ST's component, not the `LICENSE` file of this repository.

A firmware image built from this repository contains HAL and CMSIS code. If you distribute an image, include the notices above.

The PC logger needs [pyserial](https://github.com/pyserial/pyserial) (BSD-3-Clause). It is installed with pip and is not included here.
