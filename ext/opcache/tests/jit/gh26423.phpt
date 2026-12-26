--TEST--
GH-26423 (Function JIT crashes on foreach with an immediate break)
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=function
opcache.jit_buffer_size=64M
--FILE--
<?php

function packed_or_hash(array $a) {
    foreach ($a as $v) {
        break;
    }
    return $v ?? 'none';
}

function with_key(array $a) {
    foreach ($a as $k => $v) {
        break;
    }
    return ($k ?? 'none') . ' => ' . ($v ?? 'none');
}

function packed() {
    $a = [1, 2];
    foreach ($a as $v) {
        break;
    }
    return 'packed';
}

function nested(array $a) {
    $n = 0;
    foreach ($a as $b) {
        foreach ([$b, $n] as $v) {
            break;
        }
        $n += $v;
    }
    return $n;
}

function any($a) {
    foreach ($a as $v) {
        break;
    }
    return 'any';
}

$holes = [1, 2, 3];
unset($holes[0], $holes[1]);

var_dump(packed_or_hash([1, 2]));
var_dump(packed_or_hash(['a' => str_repeat('x', 3)]));
var_dump(packed_or_hash($holes));
var_dump(packed_or_hash([]));
var_dump(with_key([1, 2]));
var_dump(with_key(['a' => str_repeat('x', 3)]));
var_dump(with_key([]));
var_dump(packed());
var_dump(nested([1, 2, 3]));
var_dump(any([1]));
var_dump(any(new ArrayIterator([1])));
var_dump(any((object) ['a' => 1]));

?>
--EXPECT--
int(1)
string(3) "xxx"
int(3)
string(4) "none"
string(6) "0 => 1"
string(8) "a => xxx"
string(12) "none => none"
string(6) "packed"
int(6)
string(3) "any"
string(3) "any"
string(3) "any"
