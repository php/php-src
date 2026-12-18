--TEST--
Parameter deprecations follow the invoked declaration and yield to method deprecation
--FILE--
<?php
class Base {
    public function __construct(#[Deprecated] public bool $old = false) {}
    public function run(#[Deprecated] $old = null, $x = 0) {}
}
class Child extends Base {
    #[Deprecated]
    public function run(#[Deprecated] $old = null, $x = 0) {}
}
set_error_handler(static function ($level, $message) { echo "$message\n"; });
$obj = new Child(false);
$obj->old = true;
var_dump((new ReflectionProperty(Base::class, 'old'))->getAttributes());
(new Base)->run(null);
$partial = $obj->run(null, ...);
echo "bound\n";
$partial();
?>
--EXPECT--
Base::__construct(): Passing argument #1 ($old) is deprecated
array(0) {
}
Base::run(): Passing argument #1 ($old) is deprecated
bound
Method Child::run() is deprecated
