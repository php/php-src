--TEST--
iterator_* calls rewritten into loops behave like the calls into ext/spl
--INI--
; The arguments of the iterator_* frame in the trace of an exception keep them
; alive, e.g. a generator, while a loop has no such frame.
zend.exception_ignore_args=1
--FILE--
<?php
require __DIR__ . '/iterator_loop_scenarios.inc';

$cases = file_get_contents(__DIR__ . '/iterator_loop_cases.inc');

function run_cases(string $cases, bool $strict, bool $rewrite): string {
    /* Unqualified calls in a namespace are resolved at run time, so they are
     * not rewritten, unless the functions are imported. */
    $ns = $rewrite ? 'Rewritten' : 'Plain';
    $file = __DIR__ . DIRECTORY_SEPARATOR . 'iterator_loop_equivalence_' . ($strict ? 'strict' : 'weak') . "_$ns.inc";
    $use = $rewrite ? 'use function iterator_reduce, iterator_find, iterator_find_key, iterator_any, iterator_all, iterator_map, iterator_filter;' : '';
    file_put_contents($file, '<?php ' . ($strict ? 'declare(strict_types=1); ' : '')
        . "namespace $ns; use Log, LoggingIterator, Agg, Dtor, Typed, Exception, stdClass, ArrayObject; use function run, gen3; $use ?>"
        . $cases);
    ob_start();
    require $file;
    $out = ob_get_clean();
    $out = str_replace(["$ns\\", $file], ['NS\\', 'FILE'], $out);
    /* The only known difference: a TypeError of a callback called from a loop
     * says where it was called from, like for any call from userland code. */
    return preg_replace('/, called in FILE on line \d+/', '', $out);
}

foreach ([false, true] as $strict) {
    $rewritten = run_cases($cases, $strict, true);
    $plain = run_cases($cases, $strict, false);
    echo $strict ? "strict_types=1: " : "strict_types=0: ";
    echo $rewritten === $plain ? "same output\n" : "DIFFERENT OUTPUT\n--- plain:\n$plain\n--- rewritten:\n$rewritten\n";
    if ($strict) {
        echo $rewritten;
    }
}
?>
--CLEAN--
<?php
foreach (['weak', 'strict'] as $mode) {
    foreach (['Rewritten', 'Plain'] as $ns) {
        @unlink(__DIR__ . "/iterator_loop_equivalence_{$mode}_$ns.inc");
    }
}
?>
--EXPECT--
strict_types=0: same output
strict_types=1: same output
reduce array                16
reduce no initial           '123'
reduce empty                'init'
reduce gen                  6
reduce logging              3  [rewind valid current cb1 next valid current cb2 next valid]
find logging                2  [rewind valid current key cba1 next valid current key cbb2]
find_key logging            'b'  [rewind valid current key cba1 next valid current key cbb2]
find none                   NULL
find_key none               NULL
any/all                     array (   0 => true,   1 => false,   2 => false,   3 => true,   4 => true, )
truthiness                  array (   0 => false,   1 => true,   2 => 1,   3 => false, )
aggregate                   6  [getIterator]
aggregate find_key          'z'  [getIterator]
chain logging               40  [rewind valid current key f1 m1 r10 next valid current key f2 next valid current key f3 m3 r30 next valid]
chain find_key              'c'
chain map map filter        array (   0 => 6,   1 => 12, )
chain any                   true  [rewind valid current key m1 next valid current key m2]
chain all                   false
source TypeError            TypeError: iterator_find(): Argument #1 ($iterator) must be of type Traversable|array, int given
source TypeError chain      TypeError: iterator_map(): Argument #1 ($iterator) must be of type Traversable|array, string given
source TypeError order      TypeError: iterator_map(): Argument #1 ($iterator) must be of type Traversable|array, null given  [cb-eval]
reduce init order           TypeError: iterator_reduce(): Argument #1 ($iterator) must be of type Traversable|array, null given  [init-eval]
fcc callback                2
fcc static method           ArgumentCountError: ArrayObject::offsetExists() expects exactly 1 argument, 2 given
undefined fcc               Error: Call to undefined function NS\undefined_function_xyz()
internal cb extra args      ArgumentCountError: strlen() expects exactly 1 argument, 2 given
cb throws in filter         Exception: f  [rewind valid current key next valid current key]
cb throws in map            Exception: m
cb throws in terminal       Exception: t
iterator throws             Exception: current  [rewind valid current next valid current]
objects                     3  [dtor1 dtor2]
dtor throws on reject       Exception: dtor2  [dtor1 dtor2]
dtor throws on found        Exception: dtor1  [dtor1]
dtor throws in tail         Exception: dtor1  [dtor1]
object keys                 8  [dtor7 dtor8]

Warning: {closure:{closure:FILE:41}:41}(): Argument #2 ($x) must be passed by reference, value given in FILE on line 41

Warning: {closure:{closure:FILE:41}:41}(): Argument #2 ($x) must be passed by reference, value given in FILE on line 41
by-ref param                3

Warning: {closure:{closure:FILE:42}:42}(): Argument #1 ($x) must be passed by reference, value given in FILE on line 42

Warning: {closure:{closure:FILE:42}:42}(): Argument #1 ($x) must be passed by reference, value given in FILE on line 42
by-ref param map            6
started generator           Exception: Cannot rewind a generator that was already run
array modified in cb        6
foreach basic               array (   0 => 'a=10',   1 => 'c=30', )
foreach logging             NULL  [rewind valid current key m1 body1 next valid current key m2 body2 next valid]
foreach break               NULL  [rewind valid current key body1 next valid current key body2]
foreach continue            array (   0 => 2,   1 => 6, )
foreach return              1  [dtor2 dtor1]
foreach break 2             array (   0 => 11,   1 => 12, )
foreach continue 2          array (   0 => 11,   1 => 21, )
foreach throw in body       Exception: body  [dtor1]
foreach list                array (   0 => '21',   1 => '43', )
foreach keyed list          array (   0 => '0:1',   1 => '1:2', )
foreach property target     array (   0 => 1,   1 => 6, )
foreach nested fused        array (   0 => '12',   1 => '13',   2 => '21',   3 => '23', )
foreach generator yield     1  [dtor1 dtor2]
foreach goto                'out'
foreach finally             1  [finally dtor1]
foreach in match            5
foreach exception in cb     Exception: cb  [body1 fin dtor1]
typed callbacks             TypeError: {closure:{closure:FILE:62}:62}(): Argument #1 ($x) must be of type int, string given
typed terminal              TypeError: {closure:{closure:FILE:63}:63}(): Argument #1 ($v) must be of type int, string given
typed foreach               TypeError: {closure:{closure:FILE:64}:64}(): Argument #1 ($x) must be of type int, string given
foreach typed target        TypeError: Cannot assign string to property Typed::$v of type int  [body1]
foreach typed key           TypeError: Cannot assign string to property Typed::$k of type int  [dtor1]
filter typed key            TypeError: Cannot assign string to property Typed::$k of type int
dtor typed target           Exception: dtor1  [dtor1]
dtor key filtered           Exception: dtor1  [dtor1 dtor2]
dtor into foreach           Exception: dtor2  [dtor1 dtor2]
dtor filtered               Exception: dtor1  [dtor1]
dtor into map               Exception: dtor1  [dtor1]
dtor into reduce            Exception: dtor1  [dtor1]
dtor into any               Exception: dtor1  [dtor1]
dtor into all               Exception: dtor1  [dtor1]
dtor into find              Exception: dtor1  [dtor1]
dtor into find_key          Exception: dtor1  [dtor1]
dtor key into find          Exception: dtor1  [dtor1 dtor2]
