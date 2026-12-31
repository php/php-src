--TEST--
GH-14481 (realpath() and SplFileInfo::getRealPath inside Phar)
--EXTENSIONS--
phar
--INI--
phar.readonly=0
--FILE--
<?php
$file = __DIR__ . DIRECTORY_SEPARATOR . 'gh14481.phar';
@unlink($file);

$phar = new Phar($file);
$phar->addFromString('inner.php', "<?php echo 'hi';");
$phar->setStub("<?php __HALT_COMPILER();");
unset($phar);

$existing = "phar://" . $file . "/inner.php";
$missing  = "phar://" . $file . "/nope.php";

echo "realpath existing entry:\n";
var_dump(realpath($existing));

echo "realpath missing entry:\n";
var_dump(realpath($missing));

echo "SplFileInfo existing entry:\n";
var_dump((new SplFileInfo($existing))->getRealPath());

echo "SplFileInfo missing entry:\n";
var_dump((new SplFileInfo($missing))->getRealPath());

echo "PharFileInfo existing entry:\n";
var_dump((new PharFileInfo($existing))->getRealPath());

echo "RecursiveIteratorIterator entry:\n";
foreach (new RecursiveIteratorIterator(new Phar($file)) as $info) {
    var_dump($info->getRealPath());
}

echo "plain-filesystem branch unaffected:\n";
var_dump(realpath(__FILE__) === __FILE__);

function checkPath(string $path, string|false $expected): void {
    foreach ([realpath($path), (new SplFileInfo($path))->getRealPath()] as $actual) {
        if ($actual !== $expected) {
            var_dump($path, $expected, $actual);
        }
    }
}

chdir(__DIR__);
$phar = new Phar($file);
$phar->setAlias('alias.phar');
$phar['dir/file'] = 'test';
$root = 'phar://' . str_replace('\\', '/', realpath($file));
checkPath('phar://alias.phar/./dir/../inner.php', "$root/inner.php");
checkPath('phar://gh14481.phar/dir//file', "$root/dir/file");
checkPath('phar://alias.phar/dir', "$root/dir");
checkPath('phar://alias.phar/', "$root/");
checkPath('phar://alias.phar/missing', false);

$tar = 'phar://' . str_replace('\\', '/', realpath(__DIR__ . '/tar/files/subdirlink.tar'));
checkPath("$tar/hi/link.txt", "$tar/hi/test.txt");
checkPath("$tar/hi/link.txt", "$tar/hi/test.txt");

class TestWrapper {
    public $context;
    public function url_stat($url, $flags) {
        echo "Unexpected url_stat call\n";
        return stat(__FILE__);
    }
}
stream_wrapper_register('localtest', TestWrapper::class);
stream_wrapper_register('urltest', TestWrapper::class, STREAM_IS_URL);
checkPath('localtest://file', false);
checkPath('urltest://file', false);
checkPath('unknownwrapper://file', false);
stream_wrapper_register('PHAR', TestWrapper::class);
checkPath('PHAR://' . $file . '/inner.php', false);
stream_wrapper_unregister('phar');
stream_wrapper_register('phar', TestWrapper::class);
checkPath($existing, false);
?>
--CLEAN--
<?php
@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'gh14481.phar');
?>
--EXPECTF--
realpath existing entry:
string(%d) "phar://%sgh14481.phar/inner.php"
realpath missing entry:
bool(false)
SplFileInfo existing entry:
string(%d) "phar://%sgh14481.phar/inner.php"
SplFileInfo missing entry:
bool(false)
PharFileInfo existing entry:
string(%d) "phar://%sgh14481.phar/inner.php"
RecursiveIteratorIterator entry:
string(%d) "phar://%sgh14481.phar/inner.php"
plain-filesystem branch unaffected:
bool(true)
