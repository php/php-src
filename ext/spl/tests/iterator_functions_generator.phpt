--TEST--
iterator_to_array() and iterator_count() with a Generator
--FILE--
<?php
function t(string $name, callable $f) {
    echo "-- $name\n";
    try { var_dump($f()); } catch (Throwable $e) { echo get_class($e), ': ', $e->getMessage(), "\n"; }
}
function g() { echo "start\n"; yield 'a' => 1; echo "mid\n"; yield 'b' => 2; echo "end\n"; return 3; }
function gref() { $x = 1; yield 'r' => $x; }
function &byref() { $x = 1; yield 'r' => $x; }
function throws() { yield 1; throw new Exception('boom'); }
function objkey() { yield new stdClass => 1; }
function arrkey() { yield [] => 1; }
function nullkey() { yield null => 1; yield 1.5 => 2; yield true => 3; }
function delegate() { yield 0 => 'x'; $r = yield from g(); yield 'ret' => $r; }
function finally_gen() { try { yield 1; yield 2; } finally { echo "finally\n"; } }
class D { function __destruct() { echo "dtor\n"; } }
function dtorval() { yield new D; yield new D; }
function self_ref() { global $sg; yield 1; var_dump(iterator_to_array($sg)); yield 2; }
function self_count() { global $sc; yield 1; var_dump(iterator_count($sc)); yield 2; }
class Agg2 implements IteratorAggregate { function __construct(public Generator $g) {} function getIterator(): Generator { return $this->g; } }
class Agg implements IteratorAggregate { function getIterator(): Generator { return g(); } }
function from_array() { yield from ['x' => 1, 'y' => 2]; yield from []; yield 'z' => 3; }
function self_first() { global $sf, $sfcall; try { $sfcall($sf); } catch (Throwable $e) { echo get_class($e), ': ', $e->getMessage(), "\n"; } yield 1; }
function nullkeys() { yield null => 'first'; yield 'b' => 'second'; yield 'c' => 'third'; }
class Adv { function __construct(public ?Generator $g) {} function __destruct() { $g = $this->g; $this->g = null; $g->next(); } }
function nullkey_delegate() { yield from (function () { yield null => 'inner'; })(); yield 'o' => 'outer'; }

foreach (['iterator_to_array' => fn ($g) => iterator_to_array($g), 'list' => fn ($g) => iterator_to_array($g, false), 'count' => fn ($g) => iterator_count($g)] as $fn => $call) {
    echo "==== $fn\n";
    t('basic', fn () => $call(g()));
    t('started at first yield', function () use ($call) { $x = g(); $x->current(); return $call($x); });
    t('advanced', function () use ($call) { $x = g(); $x->current(); $x->next(); return $call($x); });
    t('closed', function () use ($call) { $x = g(); foreach ($x as $_) {} return $call($x); });
    t('twice', function () use ($call) { $x = g(); $call($x); return $call($x); });
    t('throws', fn () => $call(throws()));
    t('object key', fn () => $call(objkey()));
    t('array key', fn () => $call(arrkey()));
    t('odd keys', fn () => $call(nullkey()));
    t('delegate', fn () => $call(delegate()));
    t('by ref', fn () => $call(byref()));
    t('ref value', fn () => $call(gref()));
    t('finally', fn () => $call(finally_gen()));
    t('dtor values', function () use ($call) { $r = $call(dtorval()); echo "after\n"; return is_array($r) ? count($r) : $r; });
    t('self to_array', function () { global $sg; $sg = self_ref(); return iterator_to_array($sg); });
    t('self count', function () { global $sc; $sc = self_count(); return iterator_count($sc); });
    t('getReturn after', function () use ($call) { $x = g(); $call($x); return $x->getReturn(); });
    t('aggregate', fn () => $call(new Agg));
    t('yield from array', fn () => $call(from_array()));
    t('shared delegate', function () use ($call) {
        $in = g();
        $a = (function () use ($in) { yield 'ra' => yield from $in; })();
        $b = (function () use ($in) { yield 'rb' => yield from $in; })();
        $a->current(); $b->current();
        return [$call($a), $call($b)];
    });
    t('self before first yield', function () use ($call) { global $sf, $sfcall; $sfcall = $call; $sf = self_first(); return $call($sf); });
}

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

echo "==== IteratorAggregate returning a generator that is not new\n";
t('at first yield', function () { $x = g(); $x->current(); return iterator_to_array(new Agg2($x)); });
t('advanced', function () { $x = g(); $x->next(); return iterator_to_array(new Agg2($x)); });
t('closed', function () { $x = g(); foreach ($x as $_) {} return iterator_to_array(new Agg2($x)); });

?>
--EXPECTF--
==== iterator_to_array
-- basic
start
mid
end
array(2) {
  ["a"]=>
  int(1)
  ["b"]=>
  int(2)
}
-- started at first yield
start
mid
end
array(2) {
  ["a"]=>
  int(1)
  ["b"]=>
  int(2)
}
-- advanced
start
mid
Exception: Cannot rewind a generator that was already run
-- closed
start
mid
end
Exception: Cannot traverse an already closed generator
-- twice
start
mid
end
Exception: Cannot traverse an already closed generator
-- throws
Exception: boom
-- object key
TypeError: Cannot access offset of type stdClass on array
-- array key
TypeError: Cannot access offset of type array on array
-- odd keys

Deprecated: Using null as an array offset is deprecated, use an empty string instead in %s on line %d

Deprecated: Implicit conversion from float 1.5 to int loses precision in %s on line %d
array(2) {
  [""]=>
  int(1)
  [1]=>
  int(3)
}
-- delegate
start
mid
end
array(4) {
  [0]=>
  string(1) "x"
  ["a"]=>
  int(1)
  ["b"]=>
  int(2)
  ["ret"]=>
  int(3)
}
-- by ref
array(1) {
  ["r"]=>
  int(1)
}
-- ref value
array(1) {
  ["r"]=>
  int(1)
}
-- finally
finally
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}
-- dtor values
after
dtor
dtor
int(2)
-- self to_array
Exception: Cannot rewind a generator that was already run
-- self count
Exception: Cannot rewind a generator that was already run
-- getReturn after
start
mid
end
int(3)
-- aggregate
start
mid
end
array(2) {
  ["a"]=>
  int(1)
  ["b"]=>
  int(2)
}
-- yield from array
array(3) {
  ["x"]=>
  int(1)
  ["y"]=>
  int(2)
  ["z"]=>
  int(3)
}
-- shared delegate
start
mid
end

Deprecated: Using null as an array offset is deprecated, use an empty string instead in %s on line %d
array(2) {
  [0]=>
  array(3) {
    ["a"]=>
    int(1)
    ["b"]=>
    int(2)
    ["ra"]=>
    int(3)
  }
  [1]=>
  array(2) {
    [""]=>
    int(2)
    ["rb"]=>
    int(3)
  }
}
-- self before first yield
Error: Cannot resume an already running generator
array(1) {
  [0]=>
  int(1)
}
==== list
-- basic
start
mid
end
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}
-- started at first yield
start
mid
end
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}
-- advanced
start
mid
Exception: Cannot rewind a generator that was already run
-- closed
start
mid
end
Exception: Cannot traverse an already closed generator
-- twice
start
mid
end
Exception: Cannot traverse an already closed generator
-- throws
Exception: boom
-- object key
array(1) {
  [0]=>
  int(1)
}
-- array key
array(1) {
  [0]=>
  int(1)
}
-- odd keys
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
-- delegate
start
mid
end
array(4) {
  [0]=>
  string(1) "x"
  [1]=>
  int(1)
  [2]=>
  int(2)
  [3]=>
  int(3)
}
-- by ref
array(1) {
  [0]=>
  int(1)
}
-- ref value
array(1) {
  [0]=>
  int(1)
}
-- finally
finally
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}
-- dtor values
after
dtor
dtor
int(2)
-- self to_array
Exception: Cannot rewind a generator that was already run
-- self count
Exception: Cannot rewind a generator that was already run
-- getReturn after
start
mid
end
int(3)
-- aggregate
start
mid
end
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}
-- yield from array
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
-- shared delegate
start
mid
end
array(2) {
  [0]=>
  array(3) {
    [0]=>
    int(1)
    [1]=>
    int(2)
    [2]=>
    int(3)
  }
  [1]=>
  array(2) {
    [0]=>
    int(2)
    [1]=>
    int(3)
  }
}
-- self before first yield
Error: Cannot resume an already running generator
array(1) {
  [0]=>
  int(1)
}
==== count
-- basic
start
mid
end
int(2)
-- started at first yield
start
mid
end
int(2)
-- advanced
start
mid
Exception: Cannot rewind a generator that was already run
-- closed
start
mid
end
Exception: Cannot traverse an already closed generator
-- twice
start
mid
end
Exception: Cannot traverse an already closed generator
-- throws
Exception: boom
-- object key
int(1)
-- array key
int(1)
-- odd keys
int(3)
-- delegate
start
mid
end
int(4)
-- by ref
int(1)
-- ref value
int(1)
-- finally
finally
int(2)
-- dtor values
dtor
dtor
after
int(2)
-- self to_array
Exception: Cannot rewind a generator that was already run
-- self count
Exception: Cannot rewind a generator that was already run
-- getReturn after
start
mid
end
int(3)
-- aggregate
start
mid
end
int(2)
-- yield from array
int(3)
-- shared delegate
start
mid
end
array(2) {
  [0]=>
  int(3)
  [1]=>
  int(2)
}
-- self before first yield
Error: Cannot resume an already running generator
int(1)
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
==== IteratorAggregate returning a generator that is not new
-- at first yield
start
mid
end
array(2) {
  ["a"]=>
  int(1)
  ["b"]=>
  int(2)
}
-- advanced
start
mid
Exception: Cannot rewind a generator that was already run
-- closed
start
mid
end
Exception: Cannot traverse an already closed generator
