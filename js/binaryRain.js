export class BinaryRain {
    constructor() {
        this.canvas = document.getElementById('binaryRain');
        this.ctx = this.canvas.getContext('2d');
        this.staticCanvas = document.getElementById('staticBinaryRain');
        this.staticCtx = this.staticCanvas.getContext('2d');
        this.drops = [];
        this.animationId = null;
        this.characterSize = 20;
        
        this.init();
    }

    init() {
        this.resize();
        window.addEventListener('resize', () => this.resize());
        
        // Create drops
        this.createDrops();
        this.animate();
    }

    resize() {
        this.canvas.width = window.innerWidth;
        this.canvas.height = window.innerHeight;
        this.staticCanvas.width = window.innerWidth;
        this.staticCanvas.height = window.innerHeight;
        this.createDrops(); // Recreate drops on resize
        this.drawStatic();
    }

    createDrops() {
        this.drops = [];
        const columns = Math.floor(this.canvas.width / 20); // Spacing between columns
        const dropCount = columns * 2; // More drops for density

        for (let i = 0; i < dropCount; i++) {
            this.drops.push({
                x: Math.random() * this.canvas.width,
                y: Math.random() * this.canvas.height,
                speed: 1 + Math.random() * 2,
                length: 5 + Math.floor(Math.random() * 20),
                characters: this.generateBinaryString(10 + Math.floor(Math.random() * 20)),
                opacity: 0.1 + Math.random() * 0.18
            });
        }
    }

    drawStatic() {
        const ctx = this.staticCtx;
        const gradient = ctx.createLinearGradient(0, 0, this.staticCanvas.width, 0);
        gradient.addColorStop(0, '#777fbe');
        gradient.addColorStop(1, '#4e9ed2');

        ctx.fillStyle = '#000';
        ctx.fillRect(0, 0, this.staticCanvas.width, this.staticCanvas.height);
        ctx.font = `${this.characterSize}px "Courier New", monospace`;

        const columnCount = Math.max(1, Math.floor(this.staticCanvas.width / 24));
        for (let column = 0; column < columnCount; column++) {
            const x = (column + Math.random() * 0.5) * 24;
            const startY = Math.random() * this.staticCanvas.height;
            const characters = this.generateBinaryString(8 + Math.floor(Math.random() * 18));
            const opacity = 0.2 + Math.random() * 0.15;

            ctx.fillStyle = gradient;
            for (let i = 0; i < characters.length; i++) {
                ctx.globalAlpha = opacity * (1 - i / characters.length);
                ctx.fillText(characters[i], x, startY + i * this.characterSize);
            }
        }
        ctx.globalAlpha = 1;
    }

    generateBinaryString(length) {
        let binary = '';
        for (let i = 0; i < length; i++) {
            binary += Math.random() > 0.5 ? '1' : '0';
        }
        return binary;
    }

    animate() {
        this.ctx.fillStyle = 'rgba(0, 0, 0, 0.18)';
        this.ctx.fillRect(0, 0, this.canvas.width, this.canvas.height);
        const gradient = this.ctx.createLinearGradient(0, 0, this.canvas.width, 0);
        gradient.addColorStop(0, '#777fbe');
        gradient.addColorStop(1, '#4e9ed2');

        this.drops.forEach((drop, index) => {
            this.ctx.font = `${this.characterSize}px "Courier New", monospace`;
            
            // Draw each character with slight vertical offset
            for (let i = 0; i < drop.characters.length; i++) {
                const char = drop.characters[i];
                const y = drop.y + (i * this.characterSize);
                
                // Fade out characters towards the end
                const charOpacity = 1 - (i / drop.characters.length);
                this.ctx.fillStyle = gradient;
                this.ctx.globalAlpha = drop.opacity * charOpacity;
                this.ctx.fillText(char, drop.x, y);
            }
            this.ctx.globalAlpha = 1;

            // Move drop down
            drop.y += drop.speed;

            // Reset drop when it goes off screen
            if (drop.y > this.canvas.height + (drop.characters.length * this.characterSize)) {
                this.drops[index] = {
                    x: Math.random() * this.canvas.width,
                    y: -50,
                    speed: 1 + Math.random() * 2,
                    length: 5 + Math.floor(Math.random() * 15),
                    characters: this.generateBinaryString(10 + Math.floor(Math.random() * 15)),
                    opacity: 0.1 + Math.random() * 0.18
                };
            }
        });

        this.animationId = requestAnimationFrame(() => this.animate());
    }

    destroy() {
        if (this.animationId) {
            cancelAnimationFrame(this.animationId);
            this.animationId = null;
        }
    }
}