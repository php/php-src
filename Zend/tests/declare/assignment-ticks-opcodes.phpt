--TEST--
Assignment by reference should trigger ticks (opcodes)
--INI--
opcache.enable_cli=1
opcache.opt_debug_level=0x10000
--FILE--
<?php

declare(ticks=1);

$pid = 1;
$value =& $pid;

?>
--EXPECTF--
$_main:
     ; (lines=6, args=0, vars=2, tmps=%d)
     ; (before optimizer)
     ; %s.php:%s
     ; return  [] RANGE[0..0]
0000 TICKS 1
0001 ASSIGN CV0($pid) int(1)
0002 TICKS 1
0003 ASSIGN_REF CV1($value) CV0($pid)
0004 TICKS 1
0005 RETURN int(1)
