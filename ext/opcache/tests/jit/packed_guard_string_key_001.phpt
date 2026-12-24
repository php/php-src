--TEST--
JIT: String key access must not drop the pending packed array guard
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit_buffer_size=64M
opcache.jit=tracing
opcache.jit_hot_loop=61
--EXTENSIONS--
opcache
--FILE--
<?php
function isset_read($n) {
    $arr = [10, 11, 12, 13];
    for ($i = 0; $i < $n; $i++) {
        $z = isset($arr["k" . $i]);
        $arr["k" . $i] = $arr[$i] ?? 99;
    }
    return [$arr, $z];
}

function isset_write($n) {
    $arr = [10, 20, 30, 40];
    for ($i = 0; $i < $n; $i++) {
        $z = isset($arr["k" . $i]);
        $arr[$i] += 1;
        $arr["k" . $i] = $i;
    }
    return [$arr, $z];
}

function fetch_read($n) {
    $arr = [10, 11, 12, 13];
    for ($i = 0; $i < $n; $i++) {
        $z = $arr["k" . $i] ?? null;
        $arr["k" . $i] = $arr[$i] ?? 99;
    }
    return [$arr, $z];
}

function fetch_write($n) {
    $arr = [10, 20, 30, 40];
    for ($i = 0; $i < $n; $i++) {
        $z = $arr["k" . $i] ?? null;
        $arr[$i] += 1;
        $arr["k" . $i] = $i;
    }
    return [$arr, $z];
}

for ($c = 0; $c < 100; $c++) {
    $r = isset_read(2);
}
echo implode(",", $r[0]), "\n";
for ($c = 0; $c < 100; $c++) {
    $r = isset_write(4);
}
echo implode(",", $r[0]), "\n";
for ($c = 0; $c < 100; $c++) {
    $r = fetch_read(2);
}
echo implode(",", $r[0]), "\n";
for ($c = 0; $c < 100; $c++) {
    $r = fetch_write(4);
}
echo implode(",", $r[0]), "\n";
?>
--EXPECT--
10,11,12,13,10,11
11,21,31,41,0,1,2,3
10,11,12,13,10,11
11,21,31,41,0,1,2,3
