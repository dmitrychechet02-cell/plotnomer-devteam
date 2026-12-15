// Повторяемый прогон C-тестов: Makefile на Unix, LLVM-MinGW с ASan/UBSan на Windows.
import {
  closeSync,
  existsSync,
  mkdirSync,
  openSync,
  readdirSync,
  readFileSync,
  writeFileSync,
} from "node:fs";
import { dirname, join, resolve } from "node:path";
import { spawnSync } from "node:child_process";

const root = resolve(import.meta.dirname, "..");
const filter = process.argv[2];
if (process.argv.length > 3) {
  console.error("Использование: npm test -- [подстрока имени теста]");
  process.exit(1);
}
function run(command, args, env = process.env) {
  // Пишем вывод в файлы, а не в pipe: в песочнице агента pipe-процессы запрещены.
  const outPath = join(root, "build/tmp-unit-stdout.log");
  const errPath = join(root, "build/tmp-unit-stderr.log");
  mkdirSync(join(root, "build"), { recursive: true });
  const outFd = openSync(outPath, "w");
  const errFd = openSync(errPath, "w");
  let result;
  try {
    result = spawnSync(command, args, {
      cwd: root,
      env,
      stdio: ["ignore", outFd, errFd],
    });
  } finally {
    closeSync(outFd);
    closeSync(errFd);
  }
  result.stdout = readFileSync(outPath, "utf8");
  result.stderr = readFileSync(errPath, "utf8");
  if (result.stdout) process.stdout.write(result.stdout);
  if (result.stderr) process.stderr.write(result.stderr);
  if (result.error) console.error(result.error.message);
  return result;
}
if (process.platform !== "win32") {
  const result = run("make", ["test", ...(filter ? [`T=${filter}`] : [])]);
  process.exit(result.status ?? 1);
}

const compiler =
  process.env.UNIT_CC ?? join(root, "build/tools/llvm-mingw-20261006-ucrt-x86_64/bin/clang.exe");
if (!existsSync(compiler)) {
  console.error(
    "Нужен LLVM-MinGW UCRT с ASan/UBSan. Укажи полный путь к clang.exe в UNIT_CC (см. README).",
  );
  process.exit(1);
}
const env = {
  ...process.env,
  PATH: `${dirname(compiler)};${process.env.PATH ?? ""}`,
};
const dirs = [
  "src/gfx",
  "src/fonts",
  "src/menu",
  "src/input",
  "src/protocol",
  "src/measure",
  "src/journal",
  "src/time",
  "src/app",
  "tests/unit",
];
const sources = dirs.flatMap((dir) =>
  readdirSync(join(root, dir))
    .filter((name) => name.endsWith(".c"))
    .sort()
    .map((name) => `${dir}/${name}`),
);
sources.push("src/hal/ssd1309/ssd1309.c");
mkdirSync(join(root, "build"), { recursive: true });
const binary = join(root, "build/unit_tests.exe");
const flags = [
  "-std=c11",
  "-Wall",
  "-Wextra",
  "-Werror",
  "-Wshadow",
  "-Wstrict-prototypes",
  "-Wmissing-prototypes",
  "-Wpedantic",
  "-Wno-missing-prototypes",
  "-g",
  "-O0",
  "-fsanitize=address,undefined",
  "-fno-sanitize-recover=all",
  "-o",
  binary,
  ...sources,
];
console.log("C unit-тесты: LLVM-MinGW, -Werror, AddressSanitizer + UBSan.");
const build = run(compiler, flags, env);
if (build.status !== 0) process.exit(build.status ?? 1);
const result = run(binary, filter ? [filter] : [], env);
writeFileSync(join(root, "build/unit-tests.log"), (result.stdout ?? "") + (result.stderr ?? ""));
process.exit(result.status ?? 1);
