/**
 * ShinyEditor — Palette Labels Rework
 * Fully responsive drag & drop palette with 4 categories (0-4 slots each)
 * with user session local storage persistence.
 */

// ═══ 1. Utility Functions ═══

/**
 * Convert color components to HEX string (#rrggbb)
 */
function rgbToHex(r, g, b) {
    return "#" + ((1 << 24) + (r << 16) + (g << 8) + b).toString(16).slice(1).toUpperCase();
}

/**
 * Parse Hex string to RGB object
 */
function parseHex(hex) {
    hex = hex.replace(/^#/, '');
    if (hex.length === 3) {
        hex = hex.split('').map(c => c + c).join('');
    }
    if (hex.length !== 6 && hex.length !== 8) return null;
    return {
        r: parseInt(hex.slice(0, 2), 16),
        g: parseInt(hex.slice(2, 4), 16),
        b: parseInt(hex.slice(4, 6), 16)
    };
}

/**
 * Check if color is close to another
 */
function colorsMatch(c1, c2) {
    return c1.r === c2.r && c1.g === c2.g && c1.b === c2.b;
}

// ═══ 2. CanvasInteractor Class (Exact code from app.js) ═══

class CanvasInteractor {
    constructor(container, canvas, onUpdate) {
        this.container = container;
        this.canvas = canvas;
        this.onUpdate = onUpdate;

        this.state = {
            scale: 1,
            panning: false,
            pointX: 0,
            pointY: 0,
            startX: 0,
            startY: 0,
            cssWidth: 0,
            cssHeight: 0
        };

        this.initDOM();
        this.setupEvents();
    }

    initDOM() {
        this.canvas.style.transformOrigin = "0 0";
        this.canvas.style.transform = `translate(0px, 0px) scale(1)`;
    }

    fitToContainer() {
        if (!this.canvas.width || !this.canvas.height) return;
        
        const containerRect = this.container.getBoundingClientRect();
        const ratio = this.canvas.width / this.canvas.height;
        
        let newWidth, newHeight;
        
        if (containerRect.width / containerRect.height > ratio) {
            newHeight = containerRect.height;
            newWidth = newHeight * ratio;
        } else {
            newWidth = containerRect.width;
            newHeight = newWidth / ratio;
        }

        this.state.cssWidth = newWidth;
        this.state.cssHeight = newHeight;
        this.state.scale = 1;

        this.state.pointX = (containerRect.width - newWidth) / 2;
        this.state.pointY = (containerRect.height - newHeight) / 2;
        
        this.canvas.style.width = `${newWidth}px`;
        this.canvas.style.height = `${newHeight}px`;
        
        this.updateTransform();
    }

    updateTransform() {
        this.canvas.style.transform = `translate(${this.state.pointX}px, ${this.state.pointY}px) scale(${this.state.scale})`;
        if (this.onUpdate) this.onUpdate(this.getTransformState());
    }

    getTransformState() {
        return { ...this.state };
    }

    syncFrom(otherState) {
        this.state.scale = otherState.scale;
        this.state.pointX = otherState.pointX;
        this.state.pointY = otherState.pointY;
        this.updateTransform();
    }

    // Helper for floating zoom buttons
    zoom(factor) {
        if (!this.canvas.width || !this.canvas.height) return;
        const rect = this.container.getBoundingClientRect();
        const mouseX = rect.width / 2;
        const mouseY = rect.height / 2;

        const xs = (mouseX - this.state.pointX) / this.state.scale;
        const ys = (mouseY - this.state.pointY) / this.state.scale;

        let newScale = Math.max(0.1, Math.min(this.state.scale * factor, 50));

        this.state.pointX = mouseX - xs * newScale;
        this.state.pointY = mouseY - ys * newScale;
        this.state.scale = newScale;

        this.updateTransform();
    }

    setupEvents() {
        let initialPinchDistance = null;
        let initialScale = null;

        // Correction des événements tactiles
        this.container.addEventListener('touchstart', (e) => {
            if (e.touches.length === 2) {
                e.preventDefault();
                initialPinchDistance = Math.hypot(
                    e.touches[0].clientX - e.touches[1].clientX,
                    e.touches[0].clientY - e.touches[1].clientY
                );
                initialScale = this.state.scale;
            } else if (e.touches.length === 1 && !app.state.isPipetteActive) {
                this.state.panning = true;
                const rect = this.container.getBoundingClientRect();
                this.state.startX = (e.touches[0].clientX - rect.left) - this.state.pointX;
                this.state.startY = (e.touches[0].clientY - rect.top) - this.state.pointY;
            }
        }, { passive: false });

        this.container.addEventListener('touchmove', (e) => {
            if (e.touches.length === 2 && initialPinchDistance) {
                e.preventDefault();
                const currentDistance = Math.hypot(
                    e.touches[0].clientX - e.touches[1].clientX,
                    e.touches[0].clientY - e.touches[1].clientY
                );

                const centerX = (e.touches[0].clientX + e.touches[1].clientX) / 2;
                const centerY = (e.touches[0].clientY + e.touches[1].clientY) / 2;

                const rect = this.container.getBoundingClientRect();
                const mouseX = centerX - rect.left;
                const mouseY = centerY - rect.top;

                const xs = (mouseX - this.state.pointX) / this.state.scale;
                const ys = (mouseY - this.state.pointY) / this.state.scale;

                let newScale = initialScale * (currentDistance / initialPinchDistance);
                newScale = Math.max(0.1, Math.min(newScale, 50));

                this.state.pointX = mouseX - xs * newScale;
                this.state.pointY = mouseY - ys * newScale;
                this.state.scale = newScale;

                this.updateTransform();
            } else if (this.state.panning && e.touches.length === 1) {
                e.preventDefault();
                const rect = this.container.getBoundingClientRect();
                this.state.pointX = (e.touches[0].clientX - rect.left) - this.state.startX;
                this.state.pointY = (e.touches[0].clientY - rect.top) - this.state.startY;
                this.updateTransform();
            }
        }, { passive: false });

        this.container.addEventListener('touchend', (e) => {
            initialPinchDistance = null;
            this.state.panning = false;
        });

        // Utilisation de coordonnées strictement relatives au conteneur pour le Zoom
        this.container.addEventListener('wheel', (e) => {
            e.preventDefault();

            const rect = this.container.getBoundingClientRect();
            const mouseX = e.clientX - rect.left;
            const mouseY = e.clientY - rect.top;

            const xs = (mouseX - this.state.pointX) / this.state.scale;
            const ys = (mouseY - this.state.pointY) / this.state.scale;

            const delta = -e.deltaY;
            const factor = delta > 0 ? 1.1 : 0.9;

            let newScale = this.state.scale * factor;
            newScale = Math.max(0.1, Math.min(newScale, 50));

            this.state.pointX = mouseX - xs * newScale;
            this.state.pointY = mouseY - ys * newScale;
            this.state.scale = newScale;

            this.updateTransform();
        }, { passive: false });

        // Calculs du Pan (déplacement) basés sur le conteneur
        const startPan = (e) => {
            const isMiddleClick = e.button === 1;
            const isSpacePan = e.button === 0 && window.isSpacePressed;

            if (isMiddleClick || isSpacePan) {
                e.preventDefault();
                this.state.panning = true;

                const rect = this.container.getBoundingClientRect();
                this.state.startX = (e.clientX - rect.left) - this.state.pointX;
                this.state.startY = (e.clientY - rect.top) - this.state.pointY;

                this.container.classList.add('grabbing');
                this.container.setPointerCapture(e.pointerId);
            }
        };

        const endPan = (e) => {
            if (this.state.panning) {
                this.state.panning = false;
                this.container.classList.remove('grabbing');
                this.container.releasePointerCapture(e.pointerId);
            }
        };

        const movePan = (e) => {
            if (!this.state.panning) return;
            e.preventDefault();

            const rect = this.container.getBoundingClientRect();
            this.state.pointX = (e.clientX - rect.left) - this.state.startX;
            this.state.pointY = (e.clientY - rect.top) - this.state.startY;

            this.updateTransform();
        };

        this.container.addEventListener('pointerdown', startPan);
        this.container.addEventListener('pointermove', movePan);
        this.container.addEventListener('pointerup', endPan);
        this.container.addEventListener('pointercancel', endPan);

        this.container.addEventListener('contextmenu', (e) => {
            if (e.button === 1) e.preventDefault();
        });
    }
}

// ═══ 3. DragManager Class ═══
// Pointer-events based custom Drag & Drop system with real-time target hit-testing

class DragManager {
    constructor(appInstance) {
        this.app = appInstance;
        this.draggedColor = null; // HEX string
        this.sourceType = null;   // 'palette' or 'slot'
        this.sourceSlot = null;   // { category, index } if from category slot
        
        this.ghost = null;
        this.activeTargets = [];
        this.currentTarget = null;

        this.onPointerMove = this.onPointerMove.bind(this);
        this.onPointerUp = this.onPointerUp.bind(this);
    }

    startDrag(event, color, sourceInfo = { type: 'palette' }) {
        event.preventDefault();
        
        this.draggedColor = color;
        this.sourceType = sourceInfo.type;
        this.sourceSlot = sourceInfo.slot || null;

        // Set pointer capture to handle drags that leave elements
        event.target.setPointerCapture(event.pointerId);

        // Highlight matching pixels on canvas
        this.app.highlightColor(color);

        // Create drag visual ghost
        this.ghost = document.createElement('div');
        this.ghost.className = 'drag-ghost';
        this.ghost.style.backgroundColor = color;
        this.ghost.style.left = `${event.clientX}px`;
        this.ghost.style.top = `${event.clientY}px`;
        document.body.appendChild(this.ghost);

        // Visual states on targets
        document.querySelectorAll('.category-slot').forEach(slot => {
            slot.classList.add('active-drag');
        });
        document.getElementById('trashZone').classList.add('active-drag');

        // Bind global move/up handlers
        event.target.addEventListener('pointermove', this.onPointerMove);
        event.target.addEventListener('pointerup', this.onPointerUp);
    }

    onPointerMove(e) {
        if (!this.ghost) return;
        
        // Update ghost position
        this.ghost.style.left = `${e.clientX}px`;
        this.ghost.style.top = `${e.clientY}px`;

        // Hit testing underneath cursor
        const element = document.elementFromPoint(e.clientX, e.clientY);
        
        // Reset previous target styling
        if (this.currentTarget) {
            this.currentTarget.classList.remove('drag-over');
            this.currentTarget = null;
        }

        if (!element) return;

        // Check if cursor is over a category slot
        const slotEl = element.closest('.category-slot');
        if (slotEl) {
            slotEl.classList.add('drag-over');
            this.currentTarget = slotEl;
            return;
        }

        // Check if cursor is over the trash zone
        const trashEl = element.closest('.trash-zone');
        if (trashEl) {
            trashEl.classList.add('drag-over');
            this.currentTarget = trashEl;
        }
    }

    onPointerUp(e) {
        if (!this.ghost) return;

        e.target.releasePointerCapture(e.pointerId);
        
        // Remove event listeners
        e.target.removeEventListener('pointermove', this.onPointerMove);
        e.target.removeEventListener('pointerup', this.onPointerUp);

        const dropTarget = this.currentTarget;
        
        // Reset visual styles
        document.querySelectorAll('.category-slot').forEach(slot => {
            slot.classList.remove('active-drag', 'drag-over');
        });
        document.getElementById('trashZone').classList.remove('active-drag', 'drag-over');
        this.app.clearHighlight();

        // Remove ghost element
        if (this.ghost) {
            this.ghost.remove();
            this.ghost = null;
        }

        // Perform drop actions
        if (dropTarget) {
            if (dropTarget.classList.contains('category-slot')) {
                const cat = dropTarget.dataset.category;
                const idx = parseInt(dropTarget.dataset.index, 10);
                this.app.assignToCategory(cat, idx, this.draggedColor);
            } else if (dropTarget.id === 'trashZone') {
                if (this.sourceType === 'palette') {
                    // Delete completely from palette
                    this.app.removeColor(this.draggedColor);
                } else if (this.sourceType === 'slot') {
                    // Remove only from slot
                    this.app.unassignFromCategory(this.sourceSlot.category, this.sourceSlot.index);
                }
            }
        }

        // Reset state
        this.draggedColor = null;
        this.sourceType = null;
        this.sourceSlot = null;
        this.currentTarget = null;
    }
}

// ═══ 4. Main App Singleton ═══

const app = {
    state: {
        palette: [], // Starts completely empty
        categories: {
            belly: [null, null, null, null],
            mouth: [null, null, null, null],
            body: [null, null, null, null],
            accessories: [null, null, null, null]
        },
        spriteName: '',
        spriteWidth: 0,
        spriteHeight: 0,
        isPipetteActive: false // Match exact naming in app.js
    },

    imageData: null, // Stored canvas ImageData for pixel read & highlight
    viewport: null,
    dragManager: null,

    // DOM Caches
    ui: {},

    init() {
        this.dragManager = new DragManager(this);
        this.cacheDOM();
        this.setupEventListeners();
        
        // Initialize Interactor sync compatibility (using canvasPlane to sync highlightCanvas layers)
        this.viewport = new CanvasInteractor(
            this.ui.canvasViewport, 
            this.ui.canvasPlane, 
            () => this.updatePipetteHighlight()
        );

        // Load Session (using new version key to guarantee clean state)
        this.restoreSession();
        this.renderPalette();
        this.renderCategories();
        this.setStatus("Ready");
    },

    cacheDOM() {
        this.ui.appShell = document.querySelector('.app-shell');
        this.ui.dropZone = document.getElementById('dropZone');
        this.ui.fileInput = document.getElementById('fileInput');
        this.ui.spriteInfo = document.getElementById('spriteInfo');
        
        this.ui.pipetteBtn = document.getElementById('pipetteBtn');
        this.ui.hexInput = document.getElementById('hexInput');
        this.ui.addHexBtn = document.getElementById('addHexBtn');
        this.ui.paletteGrid = document.getElementById('paletteGrid');
        this.ui.trashZone = document.getElementById('trashZone');

        this.ui.canvasViewport = document.getElementById('canvasViewport');
        this.ui.canvasPlane = document.getElementById('canvasPlane');
        this.ui.spriteCanvas = document.getElementById('spriteCanvas');
        this.ui.highlightCanvas = document.getElementById('highlightCanvas');
        this.ui.categoriesBar = document.getElementById('categoriesBar');
        this.ui.statusBar = document.getElementById('statusBar');

        // Zoom tools DOM Cache
        this.ui.fitBtn = document.getElementById('fitBtn');
        this.ui.zoomInBtn = document.getElementById('zoomInBtn');
        this.ui.zoomOutBtn = document.getElementById('zoomOutBtn');
    },

    setupEventListeners() {
        // Initialize pipette preview canvas (loupe magnifier)
        this.ui.pipettePreview = document.createElement('canvas');
        this.ui.pipettePreview.width = 121;  // Grille de 11x11 pixels zoomés (11 * 11 = 121)
        this.ui.pipettePreview.height = 121;
        Object.assign(this.ui.pipettePreview.style, {
            position: 'fixed',
            width: '121px',
            height: '121px',
            borderRadius: '50%', // Rendre le canvas parfaitement rond
            border: '3px solid white',
            boxShadow: '0 0 10px rgba(0,0,0,0.5)',
            pointerEvents: 'none', // Empêche de bloquer le clic
            display: 'none',
            zIndex: '9999',
            backgroundColor: '#111' // Couleur de fond si on dépasse du bord de l'image
        });
        document.body.appendChild(this.ui.pipettePreview);

        // File drop zone events
        this.ui.dropZone.addEventListener('click', () => this.ui.fileInput.click());
        
        // CRITICAL: Stop propagation on input click to prevent infinite event loop with dropZone
        this.ui.fileInput.addEventListener('click', (e) => e.stopPropagation());
        
        this.ui.fileInput.addEventListener('change', (e) => this.handleFileSelect(e));
        
        this.ui.dropZone.addEventListener('dragover', (e) => {
            e.preventDefault();
            this.ui.dropZone.classList.add('dragover');
        });
        
        this.ui.dropZone.addEventListener('dragleave', () => {
            this.ui.dropZone.classList.remove('dragover');
        });
        
        this.ui.dropZone.addEventListener('drop', (e) => {
            e.preventDefault();
            this.ui.dropZone.classList.remove('dragover');
            if (e.dataTransfer.files.length > 0) {
                this.loadImage(e.dataTransfer.files[0]);
            }
        });

        // Pipette button click event
        this.ui.pipetteBtn.onclick = () => this.togglePipette();
        
        // click listener on viewport container to pick colors (matches originalContainer click handler)
        this.ui.canvasViewport.onclick = (e) => this.handlePipetteClick(e);

        // Floating zoom tools click actions
        this.ui.fitBtn.addEventListener('click', () => this.viewport.fitToContainer());
        this.ui.zoomInBtn.addEventListener('click', () => this.viewport.zoom(1.25));
        this.ui.zoomOutBtn.addEventListener('click', () => this.viewport.zoom(0.8));

        // Manual color input
        this.ui.addHexBtn.addEventListener('click', () => this.addManualHex());
        this.ui.hexInput.addEventListener('keydown', (e) => {
            if (e.key === 'Enter') this.addManualHex();
        });

        // Spacebar detection for Panning & Escape key detection for Pipette
        window.isSpacePressed = false;
        window.addEventListener('keydown', (e) => {
            if (document.activeElement.tagName === 'INPUT') return;
            if (e.code === 'Space') {
                window.isSpacePressed = true;
                this.ui.canvasViewport.classList.add('grabbing');
                if (!this.state.isPipetteActive) e.preventDefault();
            }
            if (e.key === 'Escape' && this.state.isPipetteActive) {
                this.oldTogglePipette();
            }
        });
        window.addEventListener('keyup', (e) => {
            if (e.code === 'Space') {
                window.isSpacePressed = false;
                this.ui.canvasViewport.classList.remove('grabbing');
            }
        });

        // Pointer move event on viewport container to draw magnifier glass
        this.ui.canvasViewport.addEventListener('pointermove', (e) => {
            if (!this.state.isPipetteActive || window.isSpacePressed) {
                if (this.ui.pipettePreview) this.ui.pipettePreview.style.display = 'none';
                return;
            }

            if (!this.imageData) return;

            const rect = this.ui.spriteCanvas.getBoundingClientRect();
            const xOnCanvas = e.clientX - rect.left;
            const yOnCanvas = e.clientY - rect.top;
            const xPixel = Math.floor((xOnCanvas / rect.width) * this.ui.spriteCanvas.width);
            const yPixel = Math.floor((yOnCanvas / rect.height) * this.ui.spriteCanvas.height);

            if (xPixel >= 0 && xPixel < this.ui.spriteCanvas.width &&
                yPixel >= 0 && yPixel < this.ui.spriteCanvas.height) {

                const color = this.getCanvasColorAtCoords(e.clientX, e.clientY);
                if (color) this.ui.pipetteBtn.style.color = color;

                const loupeCtx = this.ui.pipettePreview.getContext('2d');
                loupeCtx.clearRect(0, 0, 121, 121);

                loupeCtx.imageSmoothingEnabled = false;
                loupeCtx.mozImageSmoothingEnabled = false;
                loupeCtx.webkitImageSmoothingEnabled = false;

                const numPixels = 11;
                const pixelSize = 11;

                const srcX = xPixel - Math.floor(numPixels / 2);
                const srcY = yPixel - Math.floor(numPixels / 2);

                loupeCtx.drawImage(
                    this.ui.spriteCanvas,
                    srcX, srcY, numPixels, numPixels,
                    0, 0, 121, 121
                );

                // DESSIN DU CARRÉ BLANC CENTRAL (Cible du pixel pointé)
                loupeCtx.save();
                loupeCtx.strokeStyle = '#ffffff';
                loupeCtx.lineWidth = 1.5;
                // Ombre sous le carré pour qu'il reste visible même sur fond blanc
                loupeCtx.shadowColor = 'rgba(0, 0, 0, 0.6)';
                loupeCtx.shadowBlur = 2;

                const centerOffset = Math.floor(numPixels / 2) * pixelSize;
                loupeCtx.strokeRect(centerOffset, centerOffset, pixelSize, pixelSize);
                loupeCtx.restore();

                // Positionner la loupe au-dessus et à droite du curseur de la souris
                this.ui.pipettePreview.style.left = `${e.clientX + 20}px`;
                this.ui.pipettePreview.style.top = `${e.clientY - 140}px`;
                this.ui.pipettePreview.style.display = 'block';
            } else {
                this.ui.pipettePreview.style.display = 'none';
            }
        });

        this.ui.canvasViewport.addEventListener('pointerleave', () => {
            if (this.ui.pipettePreview) this.ui.pipettePreview.style.display = 'none';
        });

        // Handle window resizing
        window.addEventListener('resize', () => {
            if (this.imageData) {
                this.viewport.fitToContainer();
            }
        });
    },

    handleFileSelect(e) {
        if (e.target.files && e.target.files.length > 0) {
            this.loadImage(e.target.files[0]);
        }
    },

    // ─── Sprite & Pixel Processing ───

    loadImage(file) {
        if (!file || !file.type.startsWith('image/')) {
            this.setStatus("Error: The selected file is not a valid image");
            return;
        }

        this.setStatus(`Loading ${file.name}...`);
        const reader = new FileReader();
        reader.onload = (e) => {
            const img = new Image();
            img.onload = () => {
                this.state.spriteName = file.name;
                this.state.spriteWidth = img.width;
                this.state.spriteHeight = img.height;

                // Configure canvases and plane size properties before fitToContainer
                this.ui.spriteCanvas.width = img.width;
                this.ui.spriteCanvas.height = img.height;
                this.ui.highlightCanvas.width = img.width;
                this.ui.highlightCanvas.height = img.height;

                // Draw image on canvas
                const ctx = this.ui.spriteCanvas.getContext('2d');
                ctx.imageSmoothingEnabled = false;
                ctx.drawImage(img, 0, 0);

                // Set fake properties on the plane object for CanvasInteractor support
                this.ui.canvasPlane.width = img.width;
                this.ui.canvasPlane.height = img.height;

                this.viewport.fitToContainer();
                this.ui.canvasViewport.classList.add('has-image');

                // Read pixels & extract palette
                this.imageData = ctx.getImageData(0, 0, img.width, img.height);

                this.extractColorsFromImage();
                this.updateSpriteInfo();
                this.saveSession();
                this.setStatus("Sprite loaded and palette extracted");
            };
            img.src = e.target.result;
        };
        reader.readAsDataURL(file);
    },

    extractColorsFromImage() {
        if (!this.imageData) return;
        const data = this.imageData.data;
        const colorCounts = {};

        for (let i = 0; i < data.length; i += 4) {
            const r = data[i];
            const g = data[i+1];
            const b = data[i+2];
            const a = data[i+3];

            if (a < 128) continue; // Skip transparent/semi-transparent pixels
            
            let hex = rgbToHex(r, g, b);
            // Apply roundColor from app.js as requested
            hex = this.roundColor(hex);
            colorCounts[hex] = (colorCounts[hex] || 0) + 1;
        }

        // Sort colors by frequency
        const sortedColors = Object.keys(colorCounts).sort((a, b) => colorCounts[b] - colorCounts[a]);

        // Merge with existing colors (append new, keep old)
        const currentPaletteSet = new Set(this.state.palette);
        sortedColors.forEach(hex => {
            if (!currentPaletteSet.has(hex)) {
                this.state.palette.push(hex);
            }
        });

        this.renderPalette();
    },

    updateSpriteInfo() {
        if (!this.state.spriteName) {
            this.ui.spriteInfo.innerHTML = '';
            return;
        }
        this.ui.spriteInfo.innerHTML = `
            <div>Name: <strong>${this.state.spriteName}</strong></div>
            <div>Size: <strong>${this.state.spriteWidth} x ${this.state.spriteHeight} px</strong></div>
        `;
    },

    // ─── Pipette (Eyedropper) Implementations from app.js ───

    roundColor(hex) {
        const roundedValues = [10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150, 160, 170, 180, 190, 200, 210, 220, 230, 240, 250, 255];
        let r = parseInt(hex.slice(1, 3), 16);
        let g = parseInt(hex.slice(3, 5), 16);
        let b = parseInt(hex.slice(5, 7), 16);
        const findClosest = (val) => roundedValues.reduce((prev, curr) => 
            Math.abs(curr - val) < Math.abs(prev - val) ? curr : prev
        );
        r = findClosest(r);
        g = findClosest(g);
        b = findClosest(b);
        return "#" + ((1 << 24) + (r << 16) + (g << 8) + b).toString(16).slice(1).toUpperCase();
    },

    // Single Pipette Toggle function matching app.js
    async togglePipette() {
        if (!this.imageData) {
            this.setStatus("Please load a sprite first");
            return;
        }

        if (!window.EyeDropper) {
            this.oldTogglePipette();
            return;
        }

        const eyeDropper = new EyeDropper();
        try {
            const result = await eyeDropper.open();
            const roundedHex = this.roundColor(result.sRGBHex);
            this.addColor(roundedHex);
        } catch (e) {
            this.setStatus("Selection cancelled");
        }
    },

    oldTogglePipette() {
        this.state.isPipetteActive = !this.state.isPipetteActive;
        this.ui.pipetteBtn.classList.toggle('active', this.state.isPipetteActive);
        this.ui.canvasViewport.classList.toggle('picking', this.state.isPipetteActive);
        this.setStatus(this.state.isPipetteActive ? "EyeDropper active. Click on the sprite." : "EyeDropper deactivated");

        if (!this.state.isPipetteActive) {
            this.ui.pipetteBtn.style.color = '';
            if (this.ui.pipettePreview) this.ui.pipettePreview.style.display = 'none';
        }
    },

    oldtogglePipette() {
        this.oldTogglePipette();
    },

    getCanvasColorAtCoords(clientX, clientY) {
        if (!this.imageData) return null;

        const rect = this.ui.spriteCanvas.getBoundingClientRect();
        const xOnCanvas = clientX - rect.left;
        const yOnCanvas = clientY - rect.top;

        const xPixel = Math.floor((xOnCanvas / rect.width) * this.ui.spriteCanvas.width);
        const yPixel = Math.floor((yOnCanvas / rect.height) * this.ui.spriteCanvas.height);

        if (xPixel < 0 || xPixel >= this.ui.spriteCanvas.width ||
            yPixel < 0 || yPixel >= this.ui.spriteCanvas.height) return null;

        const ctx = this.ui.spriteCanvas.getContext('2d');
        const p = ctx.getImageData(xPixel, yPixel, 1, 1).data;
        
        // Ignore transparent pixels (alpha < 128)
        if (p[3] < 128) return null;

        const hex = rgbToHex(p[0], p[1], p[2]);
        return this.roundColor(hex);
    },

    handlePipetteClick(e) {
        if (!this.state.isPipetteActive || !this.imageData || window.isSpacePressed) return;
        
        const roundedHex = this.getCanvasColorAtCoords(e.clientX, e.clientY);

        if (roundedHex) {
            this.addColor(roundedHex);
            this.oldTogglePipette();
        }
    },

    addManualHex() {
        const value = this.ui.hexInput.value.trim();
        const rgb = parseHex(value);
        if (!rgb) {
            this.setStatus("Invalid HEX color code");
            return;
        }
        const rawHex = rgbToHex(rgb.r, rgb.g, rgb.b);
        const roundedHex = this.roundColor(rawHex);
        this.addColor(roundedHex);
        this.ui.hexInput.value = '';
    },

    // ─── Real-Time Pixel Highlighting ───

    highlightColor(colorHex) {
        if (!this.imageData) return;
        const targetRgb = parseHex(colorHex);
        if (!targetRgb) return;

        const width = this.imageData.width;
        const height = this.imageData.height;
        const data = this.imageData.data;

        // Draw highlight overlay
        const hlCtx = this.ui.highlightCanvas.getContext('2d');
        const hlImgData = hlCtx.createImageData(width, height);
        const hlData = hlImgData.data;

        for (let i = 0; i < data.length; i += 4) {
            const r = data[i];
            const g = data[i+1];
            const b = data[i+2];
            const a = data[i+3];

            // Match color (rounded comparison matches rounding rule from app.js)
            const currentHex = rgbToHex(r, g, b);
            const currentRounded = this.roundColor(currentHex);

            if (a >= 128 && currentRounded === colorHex) {
                // Highlight matches in gold yellow
                hlData[i] = 229;
                hlData[i+1] = 180;
                hlData[i+2] = 76;
                hlData[i+3] = 255;
            } else {
                // Darken out all other pixels slightly to make the highlight stand out
                hlData[i] = 0;
                hlData[i+1] = 0;
                hlData[i+2] = 0;
                hlData[i+3] = a > 0 ? 160 : 0;
            }
        }

        hlCtx.putImageData(hlImgData, 0, 0);
        this.ui.canvasViewport.classList.add('highlight-active');
    },

    clearHighlight() {
        if (!this.viewport) return;
        const hlCtx = this.ui.highlightCanvas.getContext('2d');
        hlCtx.clearRect(0, 0, this.ui.highlightCanvas.width, this.ui.highlightCanvas.height);
        this.ui.canvasViewport.classList.remove('highlight-active');
    },

    updatePipetteHighlight() {
        // Reserved for future extensions
    },

    // ─── Palette CRUD Operations ───

    addColor(hex) {
        if (this.state.palette.includes(hex)) {
            this.setStatus(`Color ${hex} already in palette`);
            return;
        }
        this.state.palette.push(hex);
        this.renderPalette();
        this.saveSession();
        this.setStatus(`Color ${hex} added to palette`);
    },

    removeColor(hex) {
        // Remove from palette
        this.state.palette = this.state.palette.filter(c => c !== hex);
        
        // Remove from all slots assigned to this color
        Object.keys(this.state.categories).forEach(cat => {
            this.state.categories[cat] = this.state.categories[cat].map(c => c === hex ? null : c);
        });

        this.renderPalette();
        this.renderCategories();
        this.saveSession();
        this.setStatus(`Color ${hex} deleted`);
    },

    // ─── Category Slots Management ───

    assignToCategory(category, index, color) {
        if (!this.state.categories[category]) return;
        this.state.categories[category][index] = color;
        this.renderCategories();
        this.saveSession();
        this.setStatus(`Color assigned to ${category} (Slot ${index + 1})`);
    },

    unassignFromCategory(category, index) {
        if (!this.state.categories[category]) return;
        this.state.categories[category][index] = null;
        this.renderCategories();
        this.saveSession();
        this.setStatus(`Color removed from ${category} (Slot ${index + 1})`);
    },

    // ─── Rendering UI ───

    renderPalette() {
        this.ui.paletteGrid.innerHTML = '';
        this.state.palette.forEach(color => {
            const bubble = document.createElement('div');
            bubble.className = 'color-bubble';
            bubble.style.backgroundColor = color;
            bubble.title = color;
            bubble.dataset.color = color;

            // Enable dragging via custom pointer events
            bubble.addEventListener('pointerdown', (e) => {
                if (this.state.isPipetteActive) return;
                this.dragManager.startDrag(e, color, { type: 'palette' });
            });

            this.ui.paletteGrid.appendChild(bubble);
        });
    },

    renderCategories() {
        this.ui.categoriesBar.innerHTML = '';
        
        // 4 Predefined categories
        const catKeys = ['belly', 'mouth', 'body', 'accessories'];
        const displayNames = {
            belly: 'Belly',
            mouth: 'Mouth',
            body: 'Body',
            accessories: 'Accessories'
        };

        catKeys.forEach(cat => {
            const card = document.createElement('div');
            card.className = 'category-card';

            const header = document.createElement('div');
            header.className = 'category-header';

            const title = document.createElement('span');
            title.className = 'category-title';
            title.textContent = displayNames[cat];

            const countVal = this.state.categories[cat].filter(c => c !== null).length;
            const count = document.createElement('span');
            count.className = 'category-count';
            count.textContent = `${countVal}/4`; // Limit is 4 slots

            header.appendChild(title);
            header.appendChild(count);
            card.appendChild(header);

            const slotsContainer = document.createElement('div');
            slotsContainer.className = 'category-slots';

            // Generate exactly 4 slots per category as requested
            for (let i = 0; i < 4; i++) {
                const slot = document.createElement('div');
                slot.className = 'category-slot';
                slot.dataset.category = cat;
                slot.dataset.index = i;

                const assignedColor = this.state.categories[cat][i];
                if (assignedColor) {
                    slot.classList.add('occupied');
                    
                    const bubble = document.createElement('div');
                    bubble.className = 'color-bubble';
                    bubble.style.backgroundColor = assignedColor;
                    bubble.title = `${assignedColor} (Click to locate)`;

                    // Drag slot bubble to relocate/delete
                    bubble.addEventListener('pointerdown', (e) => {
                        this.dragManager.startDrag(e, assignedColor, {
                            type: 'slot',
                            slot: { category: cat, index: i }
                        });
                    });

                    // Remove button overlay
                    const removeBtn = document.createElement('button');
                    removeBtn.className = 'slot-remove-btn';
                    removeBtn.innerHTML = '×';
                    removeBtn.title = 'Remove color';
                    removeBtn.addEventListener('click', (e) => {
                        e.stopPropagation();
                        this.unassignFromCategory(cat, i);
                    });

                    slot.appendChild(bubble);
                    slot.appendChild(removeBtn);
                } else {
                    const plusIcon = document.createElement('span');
                    plusIcon.className = 'slot-plus-icon';
                    plusIcon.textContent = '+';
                    slot.appendChild(plusIcon);
                }

                slotsContainer.appendChild(slot);
            }

            card.appendChild(slotsContainer);
            this.ui.categoriesBar.appendChild(card);
        });
    },

    setStatus(text) {
        if (this.ui.statusBar) {
            this.ui.statusBar.textContent = text;
        }
    },

    // ─── Local Storage Session Persistence ───

    saveSession() {
        const session = {
            palette: this.state.palette,
            categories: this.state.categories,
            spriteName: this.state.spriteName
        };
        // Use v7 session storage key to guarantee clean state
        localStorage.setItem('shiny_labels_session_v7', JSON.stringify(session));
    },

    restoreSession() {
        const stored = localStorage.getItem('shiny_labels_session_v7');
        if (!stored) {
            this.state.palette = []; // Start completely empty!
            return;
        }

        try {
            const session = JSON.parse(stored);
            if (session.palette) this.state.palette = session.palette;
            if (session.categories) {
                // Ensure every category has 4 slots
                this.state.categories = {
                    belly: [null, null, null, null],
                    mouth: [null, null, null, null],
                    body: [null, null, null, null],
                    accessories: [null, null, null, null]
                };
                Object.keys(session.categories).forEach(cat => {
                    const arr = session.categories[cat];
                    for (let i = 0; i < 4; i++) {
                        if (arr && arr[i] !== undefined) {
                            this.state.categories[cat][i] = arr[i];
                        }
                    }
                });
            }
            if (session.spriteName) this.state.spriteName = session.spriteName;
            
            this.updateSpriteInfo();
        } catch (e) {
            console.error("Failed to parse label session storage", e);
            this.state.palette = [];
        }
    }
};

// Initialize on DOM load
document.addEventListener('DOMContentLoaded', () => app.init());
