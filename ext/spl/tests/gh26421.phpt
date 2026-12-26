--TEST--
GH-26421: CachingIterator::getCache() must preserve copy-on-write semantics
--FILE--
<?php
echo "=== rewind() ===\n";
$it = new CachingIterator(new ArrayIterator([1, 2]), CachingIterator::FULL_CACHE);
foreach ($it as $v);
$cache = $it->getCache();
$it->rewind();
var_dump($cache, $it->getCache());

echo "=== next() ===\n";
$it = new CachingIterator(new ArrayIterator([10, 20, 30]), CachingIterator::FULL_CACHE);
$it->rewind();
$cache = $it->getCache();
$it->next();
var_dump($cache, $it->getCache());

echo "=== offsetSet() ===\n";
$it = new CachingIterator(new ArrayIterator(['a' => 1]), CachingIterator::FULL_CACHE);
$it->rewind();
$cache = $it->getCache();
$it['b'] = 2;
var_dump($cache, $it->getCache());

echo "=== offsetUnset() ===\n";
$cache = $it->getCache();
unset($it['missing']);
unset($it['a']);
var_dump($cache, $it->getCache());

echo "=== setFlags() ===\n";
$cache = $it->getCache();
$it->setFlags(0);
$it->setFlags(CachingIterator::FULL_CACHE);
var_dump($cache, $it->getCache());

echo "=== destructor during rewind() ===\n";
$it = new CachingIterator(new ArrayIterator([]), CachingIterator::FULL_CACHE);
$obj = new class($it) {
    public function __construct(private CachingIterator $it) {}
    public function __destruct() {
        var_dump($this->it->getCache());
    }
};
$it['tmp'] = $obj;
unset($obj);
$it->rewind();
var_dump($it->getCache());
?>
--EXPECT--
=== rewind() ===
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}
array(1) {
  [0]=>
  int(1)
}
=== next() ===
array(1) {
  [0]=>
  int(10)
}
array(2) {
  [0]=>
  int(10)
  [1]=>
  int(20)
}
=== offsetSet() ===
array(1) {
  ["a"]=>
  int(1)
}
array(2) {
  ["a"]=>
  int(1)
  ["b"]=>
  int(2)
}
=== offsetUnset() ===
array(2) {
  ["a"]=>
  int(1)
  ["b"]=>
  int(2)
}
array(1) {
  ["b"]=>
  int(2)
}
=== setFlags() ===
array(1) {
  ["b"]=>
  int(2)
}
array(0) {
}
=== destructor during rewind() ===
array(0) {
}
array(0) {
}
