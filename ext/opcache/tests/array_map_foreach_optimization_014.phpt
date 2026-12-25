--TEST--
array_map(): foreach optimization - preserve bound arguments for a runtime declaration
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.opt_debug_level=0x20000
--ENV--
A=1
--FILE--
<?php

if (getenv('A')) {
    function plusn($x, $n) {
        return $x + $n;
    }
}

var_dump(array_map(plusn(?, 2), range(1, 2)));

?>
--EXPECTF--
$_main:
     ; (lines=21, args=0, vars=0, tmps=%d)
     ; (after optimizer)
     ; %s
0000 INIT_FCALL 1 %d string("getenv")
0001 SEND_VAL string("A") 1
0002 T0 = DO_ICALL
0003 JMPZ T0 0005
0004 DECLARE_FUNCTION string("plusn") 0
0005 INIT_FCALL 1 %d string("var_dump")
0006 INIT_FCALL 2 %d string("array_map")
0007 INIT_FCALL_BY_NAME 2 string("plusn")
0008 SEND_PLACEHOLDER 1
0009 SEND_VAL_EX int(2) 2
0010 T0 = CALLABLE_CONVERT_PARTIAL %d string("{closure:pfa:%sarray_map_foreach_optimization_014.php:9}")
0011 SEND_VAL T0 1
0012 INIT_FCALL 2 %d string("range")
0013 SEND_VAL int(1) 1
0014 SEND_VAL int(2) 2
0015 T0 = DO_ICALL
0016 SEND_VAL T0 2
0017 T0 = DO_ICALL
0018 SEND_VAL T0 1
0019 DO_ICALL
0020 RETURN int(1)

plusn:
     ; (lines=4, args=2, vars=2, tmps=%d)
     ; (after optimizer)
     ; %s
0000 CV0($x) = RECV 1
0001 CV1($n) = RECV 2
0002 T2 = ADD CV0($x) CV1($n)
0003 RETURN T2

$_main:
     ; (lines=4, args=0, vars=1, tmps=%d)
     ; (after optimizer)
     ; %s
0000 T1 = DECLARE_LAMBDA_FUNCTION 4294967295 0
0001 BIND_LEXICAL T1 CV0($n)
0002 FREE T1
0003 RETURN int(1)
LIVE RANGES:
     1: 0001 - 0002 (tmp/var)

{closure:pfa:%sarray_map_foreach_optimization_014.php:9}:
     ; (lines=7, args=1, vars=2, tmps=%d)
     ; (after optimizer)
     ; %s
0000 CV0($x) = RECV 1
0001 BIND_STATIC CV1($n)
0002 INIT_FCALL 2 %d string("plusn")
0003 SEND_VAR CV0($x) 1
0004 SEND_VAR CV1($n) 2
0005 T2 = DO_UCALL
0006 RETURN T2
array(2) {
  [0]=>
  int(3)
  [1]=>
  int(4)
}
