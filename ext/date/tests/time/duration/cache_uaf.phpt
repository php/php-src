--TEST--
Time\Duration: Duration cache is safe against reentrancy
--FILE--
<?php

require __DIR__ . '/helper.inc';

class X {
    public function __destruct() {
        $GLOBALS['d'] = Time\Duration::fromSeconds(2);
    }
}

$map = new WeakMap();
$map[Time\Duration::fromSeconds(1)] = new X();
Time\Duration::fromSeconds(3);

echo f($d), PHP_EOL;

?>
--EXPECT--
+2.000000000
