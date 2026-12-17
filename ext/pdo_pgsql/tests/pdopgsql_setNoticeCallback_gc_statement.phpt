--TEST--
Pdo\Pgsql notice callback freed by the garbage collector before a statement it owns
--EXTENSIONS--
pdo
pdo_pgsql
--SKIPIF--
<?php
require __DIR__ . '/config.inc';
require dirname(__DIR__, 2) . '/pdo/tests/pdo_test.inc';
PDOTest::skip();
$db = PDOTest::factory(Pdo\Pgsql::class);
$db->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);
try {
    $db->exec("SET log_statement = 'all'");
} catch (PDOException $e) {
    die("skip cannot set log_statement");
}
?>
--FILE--
<?php
require __DIR__ . '/config.inc';
require dirname(__DIR__, 2) . '/pdo/tests/pdo_test.inc';

class NoticeHandler {
    public string $prefix;
    public ?PDOStatement $stmt = null;

    public function __construct(public PDO $db) {
        $this->prefix = str_repeat('-', 2);
    }

    public function __invoke(string $message): void {
        echo $this->prefix, " ", trim($message), PHP_EOL;
    }
}

function test(string $kind, bool $closure = false): void {
    $db = PDOTest::factory(Pdo\Pgsql::class);
    $db->exec("SET log_statement = 'all'");
    $db->exec("SET client_min_messages = log");
    $handler = new NoticeHandler($db);
    if ($kind === 'cursor') {
        $db->beginTransaction();
        $handler->stmt = $db->prepare("SELECT generate_series(1, 3)", [PDO::ATTR_CURSOR => PDO::CURSOR_SCROLL]);
        $handler->stmt->execute();
        $handler->stmt->fetch();
    } else {
        $handler->stmt = $db->prepare("SELECT ?::int");
        $handler->stmt->execute([1]);
    }
    if ($closure) {
        $callback = function (string $message) use ($handler): void {
            echo $handler->prefix, " ", trim($message), PHP_EOL;
        };
        $db->setNoticeCallback($callback);
        gc_collect_cycles();
        unset($handler);
        unset($callback);
    } else {
        $db->setNoticeCallback($handler);
        gc_collect_cycles();
        $stmt = $handler->stmt;
        unset($handler);
        unset($stmt);
    }
    unset($db);
    echo $closure ? "closure " : "", "$kind collected: ";
    var_dump(gc_collect_cycles() > 0);
}

test('prepared');
test('cursor');
test('prepared', true);
test('cursor', true);
?>
--EXPECT--
prepared collected: bool(true)
cursor collected: bool(true)
closure prepared collected: bool(true)
closure cursor collected: bool(true)
