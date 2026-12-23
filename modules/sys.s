#
# yasos - a compiler for yasos language
# Copyright (c) 2025-2026 DameChocolateYa
# Licensed under the BSD 3-Clause License.
# See LICENSE file in the project root for full license text.
#

# sys.s

# Input: rdi = status
.globl sys_exit
sys_exit:
  mov $60, %rax
  syscall

# Input: rdi = path, rsi = flags, rdx = mode
# Output: rax = fd
.globl sys_open
sys_open:
  mov %rdi, %r8
  mov %rsi, %r9
  mov %rdx, %r10

  # openat(AT_FDCWD, path, flags, mode)
  mov $257, %rax
  mov $-100, %rdi
  mov %r8, %rsi
  mov %r9, %rdx

  syscall
  ret

# Input: rdi = path
# Output: rax = status
.globl sys_unlink
sys_unlink:
  mov $263, %rax
  mov $-100, %rdi
  mov %rdi, %rsi
  mov $0, %rdx

  syscall
  ret

# Input: rdi = fd
# Output: rax = status
.globl sys_close
sys_close:
  mov $3, %rax
  syscall
  ret

# Input: rdi = fd, rsi = buffer pointer, rdx = num of bytes
# Output: rax = written bytes
.globl sys_write
sys_write:
  mov $1, %rax
  syscall
  ret

# Input: rdi = fd, rsi = buffer pointer
.globl sys_putchar
sys_putchar:
  mov $1, %rax
  mov $1, %rdx
  syscall
  ret

# Input: rdi = fd, rsi = buffer, rdx = bytes to read
# Output: rax = read bytes
.globl sys_read
sys_read:
  mov $0, %rax
  syscall
  ret

# Input: rdi = fd, rsi = offset, rdx = whence
# Output: rax = new file position
.globl sys_seek
sys_seek:
  mov $8, %rax
  syscall
  ret

# Input: xmm0 = seconds (double)
# Output: rax = status
.globl sys_sleep
sys_sleep:
  sub $16, %rsp
  movsd %xmm0, (%rsp)

  # tv_sec = trunc(seconds)
  cvttsd2si %xmm0, %rax
  mov %rax, timespec(%rip)

  # frac = seconds - (double)tv_sec
  cvtsi2sd %rax, %xmm1
  subsd %xmm1, %xmm0

  # frac * 1e9
  movsd scale(%rip), %xmm1
  mulsd %xmm1, %xmm0

  # Convert to integer nanoseconds
  cvttsd2si %xmm0, %rax
  mov %rax, 8+timespec(%rip)

  add $16, %rsp

  # nanosleep
  mov $35, %rax
  lea timespec(%rip), %rdi
  xor %rsi, %rsi
  syscall

  ret

# Input: rdi = fd
# Output: rax = status
.globl sys_fsync
sys_fsync:
  mov $74, %rax
  syscall
  ret

.section .rodata
.align 8
scale:
  .double 1000000000.0

.section .bss
.align 8
timespec:
  .skip 16
