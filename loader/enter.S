/* Stackless after entry. No firmware calls once copying begins.
 * Cache index sweeps follow Jackson Mo PSPBoot / IPL SDK. */
.set noreorder
.text
.align 6
.globl enter_linux
.ent enter_linux
enter_linux:
    mfc0 $t0,$12
    li $t1,0xfffe
    and $t0,$t0,$t1
    mtc0 $t0,$12
    ehb
    li $t2,0xa4084000
    li $t4,4096
7:  sw $zero,0($t2)
    addiu $t4,$t4,-1
    bnez $t4,7b
    addiu $t2,$t2,4
    /* First row amber while copying. */
    lui $t2,0xa400
    li $t3,0x0000afff
    li $t4,480
1:  sw $t3,0($t2)
    addiu $t4,$t4,-1
    bnez $t4,1b
    addiu $t2,$t2,4
    lui $t2,0x8800
    addu $t3,$a0,$a1
2:  lw $t4,0($a0)
    addiu $a0,$a0,4
    sw $t4,0($t2)
    bne $a0,$t3,2b
    addiu $t2,$t2,4
    mfc0 $t0,$16
    li $t1,0x800
    ext $t0,$t0,6,3
    sllv $t1,$t1,$t0
    move $t0,$zero
3:  cache 0x14,0($t0)
    cache 0x14,0($t0)
    addiu $t0,$t0,64
    bne $t0,$t1,3b
    nop
    sync
    mfc0 $t0,$16
    li $t1,0x1000
    ext $t0,$t0,9,3
    sllv $t1,$t1,$t0
    mtc0 $zero,$28
    mtc0 $zero,$29
    move $t0,$zero
4:  cache 1,0($t0)
    cache 3,0($t0)
    addiu $t0,$t0,64
    bne $t0,$t1,4b
    nop
    sync
    lui $t2,0xa400
    li $t3,0x0000ff00
    li $t4,480
5:  sw $t3,0($t2)
    addiu $t4,$t4,-1
    bnez $t4,5b
    addiu $t2,$t2,4
    sync
    move $a0,$zero
    move $a1,$zero
    lui $t9,0x8800
    nop # preserve verified profile in a2
    move $a3,$zero
    jr $t9
    nop
.end enter_linux
