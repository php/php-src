--TEST--
imagedashedline() is deprecated
--EXTENSIONS--
gd
--FILE--
<?php
$image = imagecreate(100, 100);
var_dump(imagedashedline($image, 0, 0, 99, 99, 0));
var_dump((new ReflectionFunction('imagedashedline'))->isDeprecated());
?>
--EXPECTF--
Deprecated: Function imagedashedline() is deprecated since 8.7, use imagesetstyle() together with imageline() instead in %s on line %d
bool(true)
bool(true)
