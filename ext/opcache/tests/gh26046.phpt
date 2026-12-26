--TEST--
GH-26046 (Invalid opcode for match with an assignment subject and a single arm condition)
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.optimization_level=-1
--EXTENSIONS--
opcache
--FILE--
<?php
function assign(array $a): string {
    return match ($n = count($a)) {
        0 => 'none',
        default => "$n items",
    };
}

function pre_inc(int $n): string {
    return match (++$n) {
        1 => 'one',
        default => "other $n",
    };
}

function pre_inc_var(int $n, int $k): string {
    return match (++$n) {
        $k => 'k',
        default => "other $n",
    };
}

function assign_op(int $a, int $b): string {
    return match ($a -= $b) {
        0 => 'equal',
        default => "diff $a",
    };
}

var_dump(assign([]), assign([1, 2]));
var_dump(pre_inc(0), pre_inc(5));
var_dump(pre_inc_var(1, 2), pre_inc_var(1, 3));
var_dump(assign_op(3, 3), assign_op(5, 3));
?>
--EXPECT--
string(4) "none"
string(7) "2 items"
string(3) "one"
string(7) "other 6"
string(1) "k"
string(7) "other 2"
string(5) "equal"
string(6) "diff 2"
