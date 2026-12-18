--TEST--
GH-26325: Opcache must not early-bind a class to a parent that is still being linked
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
--FILE--
<?php
$dir = __DIR__ . '/gh26325';
@mkdir($dir);

/* Inheritance cycle: CycleA extends CycleB extends CycleA. */
file_put_contents("$dir/CycleA.php", '<?php class CycleA extends CycleB {}');
file_put_contents("$dir/CycleB.php", '<?php class CycleB extends CycleA {}');

/* No cycle: Child's parent is still linking while its interface is autoloaded. */
file_put_contents("$dir/Base.php", '<?php class Base implements Iface {}');
file_put_contents("$dir/Iface.php", <<<'PHP'
<?php
try {
    class_exists('Child');
} catch (Error $e) {
    echo get_class($e), ": ", $e->getMessage(), "\n";
}
interface Iface { const K = 1; }
PHP);
file_put_contents("$dir/Child.php", '<?php class Child extends Base {}');

spl_autoload_register(function ($class) use ($dir) {
    $file = "$dir/$class.php";
    if (is_file($file)) {
        require $file;
    }
});

try {
    new CycleA;
} catch (Error $e) {
    echo get_class($e), ": ", $e->getMessage(), "\n";
}

new Base;
var_dump(class_exists('Child', false));
$child = new Child;
var_dump($child instanceof Base, $child instanceof Iface, Child::K);
?>
--CLEAN--
<?php
$dir = __DIR__ . '/gh26325';
foreach (['CycleA', 'CycleB', 'Base', 'Iface', 'Child'] as $class) {
    @unlink("$dir/$class.php");
}
@rmdir($dir);
?>
--EXPECT--
Error: Class "CycleA" not found
Error: Class "Base" not found
bool(false)
bool(true)
bool(true)
int(1)
