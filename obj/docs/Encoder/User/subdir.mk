################################################################################
# MRS Version: 2.5.0
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../docs/Encoder/User/ch32v30x_it.c \
../docs/Encoder/User/main.c \
../docs/Encoder/User/system_ch32v30x.c 

C_DEPS += \
./docs/Encoder/User/ch32v30x_it.d \
./docs/Encoder/User/main.d \
./docs/Encoder/User/system_ch32v30x.d 

OBJS += \
./docs/Encoder/User/ch32v30x_it.o \
./docs/Encoder/User/main.o \
./docs/Encoder/User/system_ch32v30x.o 

DIR_OBJS += \
./docs/Encoder/User/*.o \

DIR_DEPS += \
./docs/Encoder/User/*.d \

DIR_EXPANDS += \
./docs/Encoder/User/*.234r.expand \


# Each subdirectory must supply rules for building sources it contributes
docs/Encoder/User/%.o: ../docs/Encoder/User/%.c
	@echo 'Building file: $<'
	@echo 'Invoking: GNU RISC-V Cross C Compiler'
	riscv-none-embed-gcc -march=rv32imacxw -mabi=ilp32 -msmall-data-limit=8 -msave-restore -fmax-errors=20 -Os -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -fno-common -Wunused -Wuninitialized -g -I"c:/GitProject/CH32V307_project/Debug" -I"c:/GitProject/CH32V307_project/Core" -I"c:/GitProject/CH32V307_project/User" -I"c:/GitProject/CH32V307_project/Peripheral/inc" -std=gnu99 -MMD -MP -MF"$(@:%.o=%.d)" -MT"$(@)" -c -o "$@" "$<"
	@echo 'Finished building: $<'
	@

