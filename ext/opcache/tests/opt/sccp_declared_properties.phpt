--TEST--
SCCP propagates declared public properties of non-escaping objects
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.opt_debug_level=0x20000
opcache.preload=
zend_test.observer.enabled=0
--FILE--
<?php
class Pair {
    public $x;
    public $y;
}

function sum() {
    $p = new Pair;
    $p->x = 20;
    $p->y = 22;
    return $p->x + $p->y;
}

function partial($x) {
    $p = new Pair;
    $p->x = $x;
    $p->y = 22;
    return $p->x + $p->y;
}
?>
--EXPECTF--
$_main:
     ; (lines=1, args=0, vars=0, tmps=0)
     ; (after optimizer)
     ; %ssccp_declared_properties.php:1-21
0000 RETURN int(1)

sum:
     ; (lines=1, args=0, vars=0, tmps=0)
     ; (after optimizer)
     ; %ssccp_declared_properties.php:7-12
0000 RETURN int(42)

partial:
     ; (lines=11, args=1, vars=2, tmps=2)
     ; (after optimizer)
     ; %ssccp_declared_properties.php:14-19
0000 CV0($x) = RECV 1
0001 T2 = NEW 0 string("Pair")
0002 DO_FCALL
0003 CV1($p) = QM_ASSIGN T2
0004 ASSIGN_OBJ CV1($p) string("x")
0005 OP_DATA CV0($x)
0006 ASSIGN_OBJ CV1($p) string("y")
0007 OP_DATA int(22)
0008 T3 = FETCH_OBJ_R CV1($p) string("x")
0009 T2 = ADD T3 int(22)
0010 RETURN T2
LIVE RANGES:
     2: 0002 - 0003 (new)
