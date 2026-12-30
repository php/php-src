--TEST--
PharData::convertToData() of an empty archive to the name of another open empty archive
--EXTENSIONS--
phar
zlib
--INI--
phar.readonly=0
--FILE--
<?php
$base = __DIR__ . DIRECTORY_SEPARATOR . 'phar_convert_reuse_empty_archive';

$source = new PharData($base . '.tar');
$target = new PharData($base . '.tar.gz');

$converted = $source->convertToData(Phar::TAR, Phar::GZ);
var_dump($converted->getPath() === $target->getPath());
var_dump($source->getPath() !== $converted->getPath());

$converted['a.txt'] = 'content';
var_dump(isset($target['a.txt']));
var_dump(isset($source['a.txt']));
var_dump($target['a.txt']->getContent());

$source = new PharData($base . '.2.tar');
$target = new PharData($base . '.2.zip');

$converted = $source->convertToData(Phar::ZIP);
var_dump($converted->getPath() === $target->getPath());
var_dump($source->getPath() !== $converted->getPath());

$converted['a.txt'] = 'content';
var_dump(isset($target['a.txt']));
var_dump(isset($source['a.txt']));

$reopened = new PharData($base . '.2.tar');
var_dump(isset($reopened['a.txt']));
?>
--CLEAN--
<?php
$base = __DIR__ . DIRECTORY_SEPARATOR . 'phar_convert_reuse_empty_archive';
@unlink($base . '.tar');
@unlink($base . '.tar.gz');
@unlink($base . '.2.tar');
@unlink($base . '.2.zip');
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(false)
string(7) "content"
bool(true)
bool(true)
bool(true)
bool(false)
bool(false)
