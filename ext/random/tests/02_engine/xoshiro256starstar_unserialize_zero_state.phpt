--TEST--
GH-21731: Xoshiro256StarStar::__unserialize() must reject the all-zero state
--FILE--
<?php

try {
    var_dump(unserialize('O:32:"Random\Engine\Xoshiro256StarStar":2:{i:0;a:0:{}i:1;a:4:{i:0;s:16:"0000000000000000";i:1;s:16:"0000000000000000";i:2;s:16:"0000000000000000";i:3;s:16:"0000000000000000";}}'));
} catch (\Exception $e) {
    echo $e->getMessage(), PHP_EOL;
}

$engine = new Random\Engine\Xoshiro256StarStar(1234);
try {
    $engine->__unserialize([
        [],
        ['0000000000000000', '0000000000000000', '0000000000000000', '0000000000000000']
    ]);
} catch (\Exception $e) {
    echo $e->getMessage(), PHP_EOL;
}
var_dump(bin2hex($engine->generate()));

?>
--EXPECT--
Invalid serialization data for Random\Engine\Xoshiro256StarStar object
Invalid serialization data for Random\Engine\Xoshiro256StarStar object
string(16) "53aee3a0d945ab0b"
