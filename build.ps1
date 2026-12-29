$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build | Out-Null
    $src = Get-ChildItem Core/Src/*.c,Core/Startup/*.s,Drivers/STM32F1xx_HAL_Driver/Src/*.c
    arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -mfloat-abi=soft -std=gnu11 -Os -g3 `
        -DUSE_HAL_DRIVER -DSTM32F103xB -ICore/Inc -IDrivers/STM32F1xx_HAL_Driver/Inc `
        -IDrivers/STM32F1xx_HAL_Driver/Inc/Legacy -IDrivers/CMSIS/Device/ST/STM32F1xx/Include `
        -IDrivers/CMSIS/Include -ffunction-sections -fdata-sections -Wall -Werror `
        --specs=nano.specs --specs=nosys.specs '-TSTM32F103C8TX_FLASH.ld' `
        '-Wl,--gc-sections,-Map=build/MotorCtrl.map' $src.FullName -o build/MotorCtrl.elf
    if ($LASTEXITCODE) { throw '固件编译或链接失败' }
    arm-none-eabi-size build/MotorCtrl.elf
    if ($LASTEXITCODE) { throw '固件大小检查失败' }
    arm-none-eabi-objcopy -O ihex build/MotorCtrl.elf build/MotorCtrl.hex
    if ($LASTEXITCODE) { throw 'HEX 导出失败' }
    arm-none-eabi-objcopy -O binary build/MotorCtrl.elf build/MotorCtrl.bin
    if ($LASTEXITCODE) { throw 'BIN 导出失败' }
} finally {
    Pop-Location
}
