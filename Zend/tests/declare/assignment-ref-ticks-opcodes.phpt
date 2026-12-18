--TEST--
Assignment should trigger ticks (opcodes)
--INI--
opcache.enable_cli=1
opcache.opt_debug_level=0x10000
--FILE--
<?php

declare(ticks=1);

$value = 1;

?>
--EXPECTF--
$_main:
     ; (lines=4, args=0, vars=1, tmps=%d)
     ; (before optimizer)
     ; %s.php:%s
     ; return  [] RANGE[0..0]
0000 TICKS 1
0001 ASSIGN CV0($value) int(1)
0002 TICKS 1
0003 RETURN int(1)
