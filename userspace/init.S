# Position independent MIPS o32, no libc. PSP port maps 4002 to vfork.
.text
.set noreorder
.globl _start
_start:
 bal base
 addiu $sp,$sp,-160
base:
 move $s0,$ra
 addiu $a0,$s0,console-base
 li $a1,2
 li $a2,0
 li $v0,4005
 syscall
 bnez $a3,spawn
 move $s1,$v0
 move $s2,$zero
dup:
 move $a0,$s1
 move $a1,$s2
 li $v0,4063
 syscall
 addiu $s2,$s2,1
 slti $t0,$s2,3
 bnez $t0,dup
 nop
spawn:
 addiu $a1,$s0,banner-base
 li $a2,stopbanner-banner
 bal write
 nop
 li $v0,4002
 syscall
 bnez $a3,failure
 nop
 beqz $v0,child
 move $s1,$v0
waitchild:
 move $a0,$s1
 addiu $a1,$sp,80
 move $a2,$zero
 move $a3,$zero
 li $v0,4114
 syscall
 beqz $a3,report
 li $t0,4
 beq $v0,$t0,waitchild
 nop
failure:
 lui $t0,0xeeee
 or $v0,$v0,$t0
 sw $v0,80($sp)
report:
 lw $t0,80($sp)
 addiu $t1,$sp,103
 li $t2,8
hex:
 andi $t3,$t0,15
 addu $t3,$t3,$s0
 addiu $t3,$t3,digits-base
 lbu $t4,0($t3)
 srl $t0,$t0,4
 sb $t4,0($t1)
 addiu $t2,$t2,-1
 bnez $t2,hex
 addiu $t1,$t1,-1
 li $t0,10
 sb $t0,104($sp)
 addiu $a1,$s0,msg-base
 li $a2,endmsg-msg
 bal write
 nop
 addiu $a1,$sp,96
 li $a2,9
 bal write
 nop
hold:
 li $v0,4029
 syscall
 b hold
 nop
write:
 li $a0,1
 li $v0,4004
 syscall
 jr $ra
 nop
child:
 addiu $a0,$s0,shell-base
 sw $a0,16($sp)
 addiu $t0,$s0,interactive-base
 sw $t0,20($sp)
 sw $zero,24($sp)
 addiu $t0,$s0,path-base
 sw $t0,32($sp)
 addiu $t0,$s0,home-base
 sw $t0,36($sp)
 addiu $t0,$s0,prompt-base
 sw $t0,40($sp)
 addiu $t0,$s0,term-base
 sw $t0,44($sp)
 sw $zero,48($sp)
 addiu $a1,$sp,16
 addiu $a2,$sp,32
 li $v0,4011
 syscall
 move $a0,$v0
 li $v0,4001
 syscall
 b hold
 nop
digits: .ascii "0123456789ABCDEF"
console: .asciz "/dev/console"
shell: .asciz "/bin/msh"
interactive: .asciz "-i"
path: .asciz "PATH=/bin:/sbin"
home: .asciz "HOME=/root"
prompt: .asciz "PS1=psp # "
term: .asciz "TERM=dumb"
banner: .ascii "\nD9 PID 1 running. Starting BusyBox msh...\n"
stopbanner:
msg: .ascii "\nD9 shell stopped. Status 0x"
endmsg:
.balign 32
