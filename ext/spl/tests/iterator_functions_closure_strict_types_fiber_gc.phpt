--TEST--
iterator_reduce() called through a Closure from a strict_types file: GC while the callback is suspended
--FILE--
<?php
declare(strict_types=1);

$fiber = new Fiber(function () {
    $reduce = Closure::fromCallable('iterator_reduce');
    return $reduce([1, 2, 3], function (int $carry, int $value) {
        Fiber::suspend($value);
        return $carry + $value;
    }, 0);
});

$value = $fiber->start();
while (!$fiber->isTerminated()) {
    echo $value, "\n";
    gc_collect_cycles();
    $value = $fiber->resume();
}
var_dump($fiber->getReturn());

$fiber = new Fiber(function () {
    $reduce = Closure::fromCallable('iterator_reduce');
    $reduce([1, 2, 3], function (int $carry, int $value) {
        Fiber::suspend($value);
        return $carry + $value;
    }, 0);
});
$fiber->start();
gc_collect_cycles();
unset($fiber);
gc_collect_cycles();
echo "Done\n";

?>
--EXPECT--
1
2
3
int(6)
Done
