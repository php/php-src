--TEST--
substr_count() counts single-byte matches across SIMD batch boundaries
--FILE--
<?php
/* A batch contains 255 blocks of 16 bytes. */
$s = str_repeat("\xff", 8192);
foreach ([4079, 4080, 4081, 4096, 8161] as $length) {
    var_dump(substr_count($s, "\xff", 1, $length));
}

$s = str_repeat("abcdefgh\0ijklmno", 512);
var_dump(substr_count($s, "\0"));
var_dump(substr_count($s, "z"));
?>
--EXPECT--
int(4079)
int(4080)
int(4081)
int(4096)
int(8161)
int(512)
int(0)
