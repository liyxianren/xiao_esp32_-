// 页面加载完成后执行
document.addEventListener('DOMContentLoaded', function() {
    initNavigation();
    initSmoothScrolling();
    initProgressTracking();
    addInteractiveEffects();
});

// 初始化导航功能
function initNavigation() {
    const navLinks = document.querySelectorAll('.nav-link');
    
    navLinks.forEach(link => {
        link.addEventListener('click', function(e) {
            e.preventDefault();
            const targetId = this.getAttribute('href').substring(1);
            const targetSection = document.getElementById(targetId);
            
            if (targetSection) {
                targetSection.scrollIntoView({
                    behavior: 'smooth',
                    block: 'start'
                });
                
                // 更新激活状态
                updateActiveNavLink(this);
            }
        });
    });
}

// 更新激活的导航链接
function updateActiveNavLink(activeLink) {
    const navLinks = document.querySelectorAll('.nav-link');
    navLinks.forEach(link => link.classList.remove('active'));
    activeLink.classList.add('active');
}

// 初始化平滑滚动
function initSmoothScrolling() {
    // 监听滚动事件，更新导航状态
    window.addEventListener('scroll', function() {
        const sections = document.querySelectorAll('.section');
        const navLinks = document.querySelectorAll('.nav-link');
        
        let currentSection = '';
        sections.forEach(section => {
            const sectionTop = section.offsetTop - 100;
            const sectionHeight = section.offsetHeight;
            
            if (window.scrollY >= sectionTop && window.scrollY < sectionTop + sectionHeight) {
                currentSection = section.getAttribute('id');
            }
        });
        
        // 更新导航链接状态
        navLinks.forEach(link => {
            link.classList.remove('active');
            if (link.getAttribute('href') === '#' + currentSection) {
                link.classList.add('active');
            }
        });
    });
}

// 初始化学习进度跟踪
function initProgressTracking() {
    // 模拟学习进度
    let completedSections = 0;
    const totalSections = 5;
    
    // 监听section的可见性
    const observer = new IntersectionObserver((entries) => {
        entries.forEach(entry => {
            if (entry.isIntersecting) {
                entry.target.classList.add('section-viewed');
                updateProgress();
            }
        });
    }, {
        threshold: 0.5
    });
    
    // 观察所有section
    document.querySelectorAll('.section').forEach(section => {
        observer.observe(section);
    });
    
    function updateProgress() {
        const viewedSections = document.querySelectorAll('.section-viewed').length;
        const progress = Math.round((viewedSections / totalSections) * 100);
        
        // 更新进度显示（如果有进度条元素的话）
        const progressText = document.getElementById('progress-text');
        const progressFill = document.getElementById('progress-fill');
        
        if (progressText) {
            progressText.textContent = `学习进度: ${progress}%`;
        }
        
        if (progressFill) {
            progressFill.style.width = `${progress}%`;
        }
    }
}

// 添加交互效果
function addInteractiveEffects() {
    // 为卡片添加点击效果
    const cards = document.querySelectorAll('.feature-card, .hardware-section');
    
    cards.forEach(card => {
        card.addEventListener('mouseenter', function() {
            this.style.transform = 'scale(1.02)';
            this.style.boxShadow = '0 8px 25px rgba(0,0,0,0.15)';
        });
        
        card.addEventListener('mouseleave', function() {
            this.style.transform = 'scale(1)';
            this.style.boxShadow = '';
        });
    });
    
    // 添加打字机效果
    addTypewriterEffect();
}

// 打字机效果
function addTypewriterEffect() {
    const subtitle = document.querySelector('.section-subtitle');
    if (subtitle) {
        const text = subtitle.textContent;
        subtitle.textContent = '';
        
        let i = 0;
        const timer = setInterval(() => {
            subtitle.textContent += text.charAt(i);
            i++;
            if (i > text.length) {
                clearInterval(timer);
            }
        }, 50);
    }
}

// 显示下一个部分（用于"继续学习"按钮）
function showNextSection() {
    const sections = document.querySelectorAll('.section');
    const currentVisibleSection = document.querySelector('.section.section-viewed:last-child');
    
    if (currentVisibleSection) {
        const nextSection = currentVisibleSection.nextElementSibling;
        if (nextSection && nextSection.classList.contains('section')) {
            nextSection.scrollIntoView({
                behavior: 'smooth',
                block: 'start'
            });
        }
    }
}

// 切换帮助信息
function toggleHelp() {
    alert('学习提示：\n\n1. 按顺序学习每个章节\n2. 确保理解每个技术概念\n3. 完成每节的检查点\n4. 遇到问题可以重复阅读\n\n祝您学习愉快！');
}

// 添加键盘快捷键支持
document.addEventListener('keydown', function(e) {
    // 按Esc键回到顶部
    if (e.key === 'Escape') {
        window.scrollTo({
            top: 0,
            behavior: 'smooth'
        });
    }
    
    // 按空格键暂停/继续（如果有视频的话）
    if (e.key === ' ' && e.target.tagName !== 'INPUT') {
        e.preventDefault();
        // 这里可以添加视频控制逻辑
    }
});

// 添加懒加载功能
function initLazyLoading() {
    const images = document.querySelectorAll('img[data-src]');
    
    const imageObserver = new IntersectionObserver((entries) => {
        entries.forEach(entry => {
            if (entry.isIntersecting) {
                const img = entry.target;
                img.src = img.dataset.src;
                img.classList.add('loaded');
                imageObserver.unobserve(img);
            }
        });
    });
    
    images.forEach(img => imageObserver.observe(img));
}

// 添加深色模式切换
function toggleDarkMode() {
    document.body.classList.toggle('dark-mode');
    
    // 保存用户偏好
    const isDarkMode = document.body.classList.contains('dark-mode');
    localStorage.setItem('darkMode', isDarkMode);
}

// 初始化深色模式
function initDarkMode() {
    const savedDarkMode = localStorage.getItem('darkMode') === 'true';
    if (savedDarkMode) {
        document.body.classList.add('dark-mode');
    }
}

// 添加搜索功能
function initSearch() {
    const searchInput = document.getElementById('search-input');
    if (searchInput) {
        searchInput.addEventListener('input', function() {
            const searchTerm = this.value.toLowerCase();
            const sections = document.querySelectorAll('.section');
            
            sections.forEach(section => {
                const text = section.textContent.toLowerCase();
                if (text.includes(searchTerm)) {
                    section.style.display = 'block';
                    // 高亮搜索词
                    highlightSearchTerm(section, searchTerm);
                } else {
                    section.style.display = 'none';
                }
            });
        });
    }
}

// 高亮搜索词
function highlightSearchTerm(element, term) {
    if (term.length < 2) return;
    
    const walker = document.createTreeWalker(
        element,
        NodeFilter.SHOW_TEXT,
        null,
        false
    );
    
    const textNodes = [];
    let node;
    
    while (node = walker.nextNode()) {
        textNodes.push(node);
    }
    
    textNodes.forEach(textNode => {
        const text = textNode.textContent;
        const regex = new RegExp(term, 'gi');
        if (regex.test(text)) {
            const highlightedText = text.replace(regex, `<mark>$&</mark>`);
            const span = document.createElement('span');
            span.innerHTML = highlightedText;
            textNode.parentNode.replaceChild(span, textNode);
        }
    });
}

// 添加学习笔记功能
function initNotes() {
    const noteButtons = document.querySelectorAll('.add-note-btn');
    
    noteButtons.forEach(button => {
        button.addEventListener('click', function() {
            const sectionId = this.closest('.section').id;
            const note = prompt('请输入您的学习笔记：');
            
            if (note) {
                saveNote(sectionId, note);
                displayNote(sectionId, note);
            }
        });
    });
    
    // 加载保存的笔记
    loadSavedNotes();
}

function saveNote(sectionId, note) {
    const notes = JSON.parse(localStorage.getItem('learningNotes') || '{}');
    notes[sectionId] = note;
    localStorage.setItem('learningNotes', JSON.stringify(notes));
}

function loadSavedNotes() {
    const notes = JSON.parse(localStorage.getItem('learningNotes') || '{}');
    
    Object.keys(notes).forEach(sectionId => {
        displayNote(sectionId, notes[sectionId]);
    });
}

function displayNote(sectionId, note) {
    const section = document.getElementById(sectionId);
    if (section) {
        let noteElement = section.querySelector('.user-note');
        if (!noteElement) {
            noteElement = document.createElement('div');
            noteElement.className = 'user-note';
            section.appendChild(noteElement);
        }
        noteElement.innerHTML = `<strong>我的笔记：</strong> ${note}`;
    }
} 