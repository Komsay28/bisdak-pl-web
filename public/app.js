
// Get HTML elements
const $ = id => document.getElementById(id);

const source = $('source');
const status = $('status');
const result = $('result');


// BISDAK example program
const example = `sugod {
    numero a = 20;
    numero b = 10;
    numero result;
    karakter grade = 'A';

    result = a + b;
    result = result * 2;

    ipakita(result);
    ipakita(grade);
} human`;


// Store compilation results
let tab = 'output';

let views = {
    output: 'Run a program to see its results.',
    machine: '',
    mips: ''
};

let compiler;
let out = [];
let errors = [];


// Update editor line numbers
function update() {

    $('lines').textContent = source.value
        .split('\n')
        .map((_, i) => i + 1)
        .join('\n');

    $('lines').scrollTop = source.scrollTop;
}


// Set the editor's source code
function setSource(code) {

    source.value = code;
    update();
}


// Display the example on startup
setSource(example);


// Display the same example inside the tutorial
$('example-code').textContent = example;


// Update line numbers when typing or scrolling
source.addEventListener('input', update);

source.addEventListener('scroll', update);


// Allow indentation using the Tab key
source.addEventListener('keydown', e => {

    if (e.key === 'Tab') {

        e.preventDefault();

        source.setRangeText(
            '    ',
            source.selectionStart,
            source.selectionEnd,
            'end'
        );

        update();
    }
});


// Display the selected result tab
function show(selectedTab) {

    tab = selectedTab;

    result.textContent =
        views[selectedTab] || 'No results yet.';

    document.querySelectorAll('[data-tab]')
        .forEach(button => {

            button.classList.toggle(
                'active',
                button.dataset.tab === selectedTab
            );
        });
}


// Handle result tab selection
document.querySelectorAll('[data-tab]')
    .forEach(button => {

        button.onclick = () => {
            show(button.dataset.tab);
        };
    });


// Open the combined tutorial and example
$('tutorial').onclick = () => {

    $('help').showModal();
};


// Close the tutorial
$('close').onclick = () => {

    $('help').close();
};


// Load the example into the editor
$('sample').onclick = () => {

    if (
        source.value !== example &&
        source.value.trim() !== '' &&
        !confirm('Replace your current code with the example?')
    ) {
        return;
    }

    setSource(example);

    $('help').close();

    source.focus();
};


// Disable Run until the compiler is loaded
$('run').disabled = true;


// Load the WebAssembly compiler
const script = document.createElement('script');

script.src = 'bisdak.js';


// Handle missing compiler files
script.onerror = () => {

    status.textContent =
        'Compiler missing. Run build.cmd before deployment.';
};


// Initialize the compiler
script.onload = async () => {

    try {

        compiler = await createBisdak({

            print: text => out.push(text),

            printErr: text => errors.push(text)

        });

        $('run').disabled = false;

        status.textContent =
            'Ready | Bottom-Up Parsing (LALR)';

    } catch (error) {

        status.textContent =
            'Compiler load failed: ' + error.message;
    }
};

document.head.append(script);


// Compile and execute BISDAK source code
function run() {

    if (!compiler) {
        return;
    }

    // Limit the source code size
    if (
        new TextEncoder().encode(source.value).length > 250000
    ) {

        status.textContent = 'Source is too large.';

        return;
    }

    // Clear previous results
    out = [];
    errors = [];

    try {

        // Call the C function through WebAssembly
        const rc = compiler.ccall(

            'bisdak_run',

            'number',

            ['string'],

            [source.value]

        );

        // Combine the compiler output
        const text = out.join('\n');

        // Locate machine code and MIPS sections
        const a = text.indexOf(
            '=== MACHINE CODE TRANSLATION ==='
        );

        const b = text.indexOf(
            '=== MIPS64 INSTRUCTIONS ===',
            Math.max(0, a)
        );


        // Check for compilation errors
        if (rc) {

            views = {

                output: errors.join('\n') ||
                    'Naay error bai!',

                machine: '',

                mips: ''

            };

            status.textContent = 'Compilation failed';

        } else {

            // Separate the three compilation results
            views = {

                output: text.slice(0, a)
                    .replace(
                        /^=== COMPILED RESULT ===\n/,
                        ''
                    )
                    .trimEnd(),

                machine: text.slice(a, b).trim(),

                mips: text.slice(b)
                    .replace(
                        /^=== MIPS64 INSTRUCTIONS ===\n/,
                        ''
                    )
                    .trim()

            };

            status.textContent = 'Compilation successful';
        }

        // Display the compiled output
        show('output');

    } catch (error) {

        views = {

            output: String(error),

            machine: '',

            mips: ''

        };

        show('output');

        status.textContent =
            'Runtime error; reload if necessary.';
    }
}


// Run button
$('run').onclick = run;


// F5 keyboard shortcut
document.addEventListener('keydown', e => {

    if (e.key === 'F5') {

        e.preventDefault();

        run();
    }
});
