--TEST--
iterator_* calls are rewritten into loops only when the callbacks are closures known at compile time
--FILE--
<?php
namespace Test {
    /* Prints the iterator_* functions on the stack: none if the call has been
     * rewritten into a loop. */
    function frames(): bool {
        $names = array_column((new \Exception)->getTrace(), 'function');
        echo '[', implode(' < ', array_filter($names, fn ($n) => str_starts_with($n, 'iterator_'))), "]\n";
        return true;
    }

    $f = fn ($x) => frames();

    echo "rewritten:\n";
    \iterator_find([1], fn ($x) => frames());
    \iterator_reduce(\iterator_map(\iterator_filter([1], fn ($x) => frames()), fn ($x) => frames()), fn ($c, $x) => frames());
    foreach (\iterator_map([1], fn ($x) => frames()) as $v) {}

    /* The inner calls create LazyIterators, which call their callbacks from
     * the frame consuming them: the rewritten loop. */
    echo "terminal rewritten, inner calls not:\n";
    \iterator_any(\iterator_map([1], $f), fn ($x) => frames());
    \iterator_any(\iterator_values(\iterator_map([1], fn ($x) => frames())), fn ($x) => frames());

    echo "not rewritten:\n";
    /* Resolved at run time. */
    iterator_find([1], fn ($x) => frames());
    /* Callback not known to be a closure at compile time. */
    \iterator_find([1], $f);
    \iterator_find([1], 'Test\frames');
    /* Named arguments. */
    \iterator_find(iterator: [1], callback: fn ($x) => frames());
    /* Lazy functions alone are not rewritten. */
    \iterator_to_array(\iterator_map([1], fn ($x) => frames()));
}
?>
--EXPECT--
rewritten:
[]
[]
[]
[]
[]
terminal rewritten, inner calls not:
[]
[]
[]
[]
not rewritten:
[iterator_find]
[iterator_find]
[iterator_find]
[iterator_find]
[iterator_to_array]
