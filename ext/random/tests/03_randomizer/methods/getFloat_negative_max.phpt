--TEST--
Random: Randomizer: getFloat(): [-PHP_FLOAT_MAX, -PHP_FLOAT_MAX] is handled correctly
--FILE--
<?php

use Random\Engine;
use Random\IntervalBoundary;
use Random\Randomizer;

final class MaxEngine implements Engine
{
    public function generate(): string
    {
        return "\xff\xff\xff\xff\xff\xff\xff\xff";
    }
}

$r = new Randomizer(new MaxEngine());

printf("%.17g\n", $r->getFloat(-PHP_FLOAT_MAX, -PHP_FLOAT_MAX, IntervalBoundary::ClosedClosed));

?>
--EXPECT--
-1.7976931348623157e+308
