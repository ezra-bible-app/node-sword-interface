// Benchmark script for performance profiling
// Run with: node --prof scripts/benchmark.js
// Then process: node --prof-process isolate-*.log > profile.txt
const NodeSwordInterface = require('../index.js');
const moduleName = 'KJVA';

async function benchmark(name, operation, iterations) {
    const times = [];
    let result;

    for (let i = 0; i < iterations; i++) {
        const start = process.hrtime.bigint();
        result = await operation();
        const end = process.hrtime.bigint();
        times.push(Number(end - start) / 1_000_000);
    }

    const average = times.reduce((sum, duration) => sum + duration, 0) / times.length;
    const min = Math.min(...times);
    const max = Math.max(...times);
    const itemCount = Array.isArray(result) ? `, ${result.length} items` : '';

    console.log(`  ${name}: avg ${average.toFixed(2)} ms, min ${min.toFixed(2)} ms, max ${max.toFixed(2)} ms${itemCount}`);
}

async function runBenchmark() {
    const nsi = new NodeSwordInterface();
    
    // Check if the selected module is installed
    const localModules = nsi.getAllLocalModules();
    const moduleInstalled = localModules.some(m => m.name === moduleName);
    
    if (!moduleInstalled) {
        console.log(`${moduleName} module is not installed. Please install it first.`);
        console.log('Available modules:', localModules.map(m => m.name).join(', '));
        return;
    }
    
    nsi.enableMarkup();

    const iterations = 3;
    const bookCodes = nsi.getBookList(moduleName);
    const firstBookCode = bookCodes[0];

    if (!firstBookCode) {
        console.log(`${moduleName} does not contain any books to benchmark.`);
        return;
    }

    const references = [
        `${firstBookCode}.1.1`,
        `${firstBookCode}.1.2`,
        `${firstBookCode}.1.3`
    ];
    const searchTerm = 'God';

    console.log(`Running ${iterations} iterations of public API benchmarks for ${moduleName} with markup enabled...`);
    console.log('Use --prof flag to generate V8 profiler output\n');

    const benchmarks = [
        ['getAllLocalModules', () => nsi.getAllLocalModules()],
        ['getLocalModule', () => nsi.getLocalModule(moduleName)],
        ['getBookList', () => nsi.getBookList(moduleName)],
        ['getReferenceText', () => nsi.getReferenceText(moduleName, references[0])],
        ['getChapterText', () => nsi.getChapterText(moduleName, firstBookCode, 1)],
        ['getBookText', () => nsi.getBookText(moduleName, firstBookCode)],
        ['getVersesFromReferences', () => nsi.getVersesFromReferences(moduleName, references)],
        ['getModuleSearchResults', () => nsi.getModuleSearchResults(moduleName, searchTerm, undefined, 'phrase', firstBookCode)],
        ['getBibleText', () => nsi.getBibleText(moduleName)]
    ];

    for (const [name, operation] of benchmarks) {
        await benchmark(name, operation, iterations);
    }

    console.log('\nBenchmark complete!');
}

runBenchmark().catch(console.error);
