--TEST--
Report supplied deprecated parameters in declaration order, including explicit defaults
--FILE--
<?php
function f(#[Deprecated('omit this', since: '2.4')] $old = null, #[Deprecated] $b = 0, $c = 0) {
    yield 1;
}
set_error_handler(static function ($level, $message) {
    if ($level !== E_USER_DEPRECATED) throw new Exception($message);
    echo "$message\n";
});
f();
f(c: 1);
call_user_func_array('f', ['c' => 2]);
$ref = new ReflectionFunction('f');
var_dump($ref->getParameters()[0]->getAttributes(Deprecated::class)[0]->newInstance()->since);
$ref->invokeArgs(['b' => 0]);
$callable = f(...);
$callable(c: 3);
$g = $callable(...['b' => 0, 'old' => null]);
echo "created\n";
?>
--EXPECT--
string(3) "2.4"
f(): Passing argument #2 ($b) is deprecated
f(): Passing argument #1 ($old) is deprecated since 2.4, omit this
f(): Passing argument #2 ($b) is deprecated
created
