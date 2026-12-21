--TEST--
spl_autoload() ignores class names containing path separators or a NUL byte
--FILE--
<?php

$dir = __DIR__ . '/spl_autoload_unsafe_class_name_tmp';
@mkdir($dir);
set_include_path($dir);
spl_autoload_extensions('.inc');

file_put_contents($dir . '/validclassname.inc', "<?php class ValidClassName {}\n");
file_put_contents(__DIR__ . '/outsidemarker.inc', "<?php class OutsideMarker {}\n");

spl_autoload('ValidClassName');
var_dump(class_exists('ValidClassName', false));

spl_autoload('../outsidemarker');
var_dump(class_exists('OutsideMarker', false));

spl_autoload("\\\\outsidemarker");
var_dump(class_exists('OutsideMarker', false));

spl_autoload('//outsidemarker');
var_dump(class_exists('OutsideMarker', false));

spl_autoload("validclassname\0ignored");
var_dump(class_exists('ValidClassName', false));

@unlink($dir . '/validclassname.inc');
@unlink(__DIR__ . '/outsidemarker.inc');
@rmdir($dir);

?>
--EXPECT--
bool(true)
bool(false)
bool(false)
bool(false)
bool(true)
