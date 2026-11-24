--TEST--
opcache file cache: closure in attribute argument on promoted property (attribute compiled twice)
--EXTENSIONS--
opcache
--FILE--
<?php
$dir = __DIR__ . '/file_cache_closure_attribute_promoted_property';
$cache = "$dir/cache";
$script = "$dir/attr.php";
mkdir($cache, 0777, true);

// For a promoted property the attribute is compiled twice (parameter and property);
// both copies reference the same constant-expression AST that holds the closure's op_array.
file_put_contents($script, <<<'PHP'
<?php
class Callback
{
    public function __construct(
        #[\MyAttribute(static function (): string { return 'closure-from-cache'; })]
        public array $data = [],
    ) {}
}
PHP);

// Both children get the identical command line, so they share one OPcache system ID:
// the first one populates the file cache, the second one must be served from it.
$ext = ini_get('extension_dir');
$opcache = PHP_OS_FAMILY === 'Windows' ? 'php_opcache.dll' : 'opcache.so';
$cmd = [PHP_BINARY, '-n', '-d', 'extension_dir="' . $ext . '"'];
if (file_exists($ext . DIRECTORY_SEPARATOR . $opcache)) {
    array_push($cmd, '-d', 'zend_extension=opcache');
}
array_push($cmd,
    '-d', 'opcache.enable_cli=1',
    '-d', 'opcache.file_cache="' . $cache . '"',
    '-d', 'opcache.file_cache_only=1',
    '-d', 'opcache.file_update_protection=0',
    '-r', <<<'PHP'
var_dump(opcache_is_script_cached_in_file_cache($argv[1]));
require $argv[1];
$param = (new ReflectionParameter([Callback::class, '__construct'], 0))->getAttributes()[0]->getArguments()[0];
$prop  = (new ReflectionProperty(Callback::class, 'data'))->getAttributes()[0]->getArguments()[0];
echo "param: ", $param(), "\n";
echo "prop: ",  $prop(), "\n";
PHP,
    $script,
);

foreach (['cold', 'warm'] as $phase) {
    echo "$phase:\n";
    $proc = proc_open($cmd, [1 => ['pipe', 'w'], 2 => ['redirect', 1]], $pipes);
    if ($proc === false) {
        echo "could not spawn child\n";
        continue;
    }
    echo stream_get_contents($pipes[1]);
    fclose($pipes[1]);
    echo "child exit code: ", proc_close($proc), "\n";
}
?>
--CLEAN--
<?php
function removeDirRecursive(string $dir): void {
    if (!is_dir($dir)) return;
    $iterator = new RecursiveIteratorIterator(
        new RecursiveDirectoryIterator($dir, FilesystemIterator::SKIP_DOTS),
        RecursiveIteratorIterator::CHILD_FIRST,
    );
    foreach ($iterator as $fileinfo) {
        $fileinfo->isDir() ? rmdir($fileinfo->getPathname()) : unlink($fileinfo->getPathname());
    }
    rmdir($dir);
}
removeDirRecursive(__DIR__ . '/file_cache_closure_attribute_promoted_property');
?>
--EXPECT--
cold:
bool(false)
param: closure-from-cache
prop: closure-from-cache
child exit code: 0
warm:
bool(true)
param: closure-from-cache
prop: closure-from-cache
child exit code: 0
