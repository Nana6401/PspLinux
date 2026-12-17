# Native position independent MIPS o32, one executable per command.
.set noreorder
.text
.globl _start
.macro msg label,end
 li $a0,1
 addiu $a1,$s0,\label-base
 li $a2,\end-\label
 li $v0,4004
 syscall
.endm
_start:
 bal base
 addiu $sp,$sp,-64
base:
 move $s0,$ra
 addiu $s1,$s0,mountpoint-base
#ifdef SAVEON
 move $a0,$s1
 li $a1,0700
 li $v0,4039
 syscall
 bnez $a3,fail
 nop
 addiu $a0,$s0,device-base
 move $a1,$s1
 addiu $a2,$s0,fstype-base
 li $a3,1054
 sw $zero,16($sp)
 li $v0,4021
 syscall
 beqz $a3,mounted
 nop
 move $a0,$s1
 li $v0,4040
 syscall
 b fail
 nop
mounted:
 msg ready,endready
 b success
 nop
#else
 move $a0,$s1
 move $a1,$zero
 move $a2,$zero
 li $v0,4005
 syscall
 beqz $a3,opened
 move $s2,$v0
#ifdef POWEROFF
 li $t0,2
 beq $v0,$t0,shutdown
 nop
#endif
 b fail
 nop
opened:
 move $a0,$s2
 li $v0,4342
 syscall
 bnez $a3,fail
 nop
 move $a0,$s2
 li $v0,4006
 syscall
 bnez $a3,fail
 nop
 move $a0,$s1
 move $a1,$zero
 li $v0,4052
 syscall
 bnez $a3,fail
 nop
 move $a0,$s1
 li $v0,4040
 syscall
 bnez $a3,fail
 nop
 msg closed,endclosed
#ifdef POWEROFF
shutdown:
 li $v0,4036
 syscall
 bnez $a3,fail
 nop
 msg off,endoff
 li $a0,0xfee1dead
 li $a1,672274793
 li $a2,0x4321fedc
 move $a3,$zero
 li $v0,4088
 syscall
 b fail
 nop
#endif
#endif
success:
 b quit
 move $a0,$zero
fail:
 msg error,enderror
 li $a0,1
quit:
 li $v0,4001
 syscall
mountpoint: .asciz "/save"
device: .asciz "/dev/savevol"
fstype: .asciz "vfat"
ready: .ascii "Mounted /save. Use saveoff or poweroff when done.\n"
endready:
closed: .ascii "Unmounted /save.\n"
endclosed:
off: .ascii "Powering off...\n"
endoff:
error:
#ifdef SAVEON
 .ascii "Mount failed. Check STREET.SAV or existing /save.\n"
#else
 .ascii "Stopped. Try cd / and check /save and I/O errors.\n"
#endif
enderror:
.balign 32
