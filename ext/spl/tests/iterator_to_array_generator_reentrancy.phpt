--TEST--
iterator_to_array() with a Generator that is advanced while an entry is stored
--FILE--
<?php
function t(string $name, callable $f) {
    echo "-- $name\n";
    try { var_dump($f()); } catch (Throwable $e) { echo get_class($e), ': ', $e->getMessage(), "\n"; }
}
function nullkeys() { yield null => 'first'; yield 'b' => 'second'; yield 'c' => 'third'; }
class Adv { function __construct(public ?Generator $g) {} function __destruct() { $g = $this->g; $this->g = null; $g->next(); } }
function nullkey_delegate() { yield from (function () { yield null => 'inner'; })(); yield 'o' => 'outer'; }

echo "==== error handler that advances the generator\n";
foreach (['nullkeys', 'nullkey_delegate'] as $f) {
    $h = $f();
    set_error_handler(function () use (&$h) { $h->next(); return true; });
    t($f, fn () => iterator_to_array($h));
    restore_error_handler();
}

echo "==== destructor of an overwritten value that advances the generator\n";
t('same key', function () {
    $d = (function () use (&$d) { yield 'k' => new Adv($d); yield 'k' => 'second'; yield 'z' => 'third'; })();
    return iterator_to_array($d);
});
t('same key, delegated', function () {
    $d = (function () use (&$d) { yield from (function () use (&$d) { yield 'k' => new Adv($d); yield 'k' => 'inner'; })(); })();
    return iterator_to_array($d);
});

?>
--EXPECT--
==== error handler that advances the generator
-- nullkeys
array(2) {
  [""]=>
  string(5) "first"
  ["c"]=>
  string(5) "third"
}
-- nullkey_delegate
array(1) {
  [""]=>
  string(5) "inner"
}
==== destructor of an overwritten value that advances the generator
-- same key
array(1) {
  ["k"]=>
  string(6) "second"
}
-- same key, delegated
array(1) {
  ["k"]=>
  string(5) "inner"
}
