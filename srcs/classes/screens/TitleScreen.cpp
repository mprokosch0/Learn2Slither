#include "learn2Slither.hpp"

static void	fillBoardText(Board const &b, std::vector<std::vector<std::pair<int, int>>> &bT)
{
	bT.reserve(b.getHeight());
	auto &grid = b.getGrid();
	for (size_t i = 0; i < grid.size(); i++)
	{
		bT.emplace_back(b.getWidth(), std::pair<int, int>(0, 0));
		for (size_t j = 0; j < grid[i].size(); j++)
		{
			std::pair<int, int> &val = bT[i][j];
			val.first = std::rand() % 4;
			val.second = std::rand() % 2;
		}
	}
}

TitleScreen::TitleScreen(size_t width, size_t height, Engine &engine): IScreen(width, height),
	_theme(engine.getTheme()), _b(15, 15), _bTextures(), _a(),
	_snakeText(engine.getTextures().at("./assets/Snake.xpm")),
	_desertTitleText(engine.getTextures().at("./assets/desertTitle.xpm")),
	_plainTitleText(engine.getTextures().at("./assets/plainTitle.xpm")),
	_waterTitleText(engine.getTextures().at("./assets/waterTitle.xpm")),
	_tPoint(std::chrono::steady_clock::now())
{
	this->_a.importModel("./models/1M.mdl");
	const Theme &t = THEMES[this->_theme % 3];
	this->_buttons.emplace_back((box){(static_cast<int>(width) / 2) - 150,
			(static_cast<int>(height) / 2) + 150, 300, 50}, t.inner, t.hover,
			t.borderBtn, t.borderHover, t.hover, t.borderHover,
			Text("Play", 1.f, t.textMain, t.textMain), true,
			[width, height, &engine]()
			{
				engine.prepareNextScreen(std::make_unique<SelectScreen>(width, height, engine));
			});
	this->_buttons.emplace_back((box){(static_cast<int>(width) / 2) - 150,
			(static_cast<int>(height) / 2) + 225, 300, 50}, t.inner, t.hover,
			t.borderBtn, t.borderHover, t.hover, t.borderHover,
			Text("Quit", 1.f, t.textMain, t.textMain), true,
			[&engine]()
			{
				engine.quit();
			});
	fillBoardText(this->_b, this->_bTextures);
}

void	TitleScreen::updateTheme(void)
{
	const Theme &t = THEMES[this->_theme % 3];
	for (auto &b : this->_buttons)
		b.setColors(t.inner, t.hover, t.borderBtn, t.borderHover,
			t.hover, t.borderHover, t.textMain, t.textMain);
}

void	TitleScreen::update(void)
{
	if (std::chrono::duration<double>(std::chrono::steady_clock::now() - this->_tPoint).count() < 0.10)
		return ;
	this->_tPoint = std::chrono::steady_clock::now();
	Actions act = this->_a.chooseAction();
	double reward = this->_b.snakeMove(act);
	Interpreter t(this->_b.getSnakeViews(), reward, act,
							this->_b.hasWon(), this->_b.hasLost());
	this->_a.updateQTable(t);
	if (this->_b.hasLost())
	{
		this->_b.reset();
		this->_a.setState(Interpreter(this->_b.getSnakeViews(),
				0, Actions::FORWARD, 0, 0).getState());
	}
}

void	TitleScreen::onKeyDown(int keycode)
{
	updateKeyHooks(static_cast<keycodes>(keycode), HOOK_DOWN);
}

void	TitleScreen::onKeyUp(int keycode)
{
	updateKeyHooks(static_cast<keycodes>(keycode), HOOK_UP);
}

void	TitleScreen::onMouseDown(int button, int x, int y)
{
	(void)x, (void)y;
	if (button == M_LEFT_CLICK && !this->_hooks.mouseLeft)
	{
		for (Button &but : this->_buttons)
		{
			if (but.isMouseOn())
			{
				but.click();
				break ;
			}
		}
	}
	updateMouseHooks(button, HOOK_DOWN);
}

void	TitleScreen::onMouseUp(int button, int x, int y)
{
	(void)x, (void)y;
	updateMouseHooks(button, HOOK_UP);
}

void	TitleScreen::onMouseMove(int x, int y)
{
	for (Button &but : this->_buttons)
	{
		but.clearHover();
		but.hoverIfOnButton(x, y);
	}
}

void	TitleScreen::renderSnake(Image &img) const
{
	Directions dir = this->_b.getSnakeOrientation();
	std::pair<int, int> bSize = this->_snakeText.getBlockSize();
	std::array<int, 4>	snakeOrientText({0, 3, 2, 1});
	const auto &views = this->_b.getSnakeViews();
	const auto &view = views[0];
	size_t	appleDist = 0;
	for (appleDist = 0; appleDist < view.size(); appleDist++)
		if (view[appleDist] == GridValues::GREEN_APPLE
			|| view[appleDist] == GridValues::RED_APPLE)
			break ;
	appleDist++;
	const int tab[5] = {0, 4, 3, 2, 1};
	if (appleDist >= view.size() || appleDist >= 5)
		appleDist = 0;
	appleDist = tab[appleDist];
	float zoom = 6.f;
	bSize.first *= zoom;
	bSize.second *= zoom;
	auto &snake = this->_b.getSnakePos();
	if (!snake.size())
		return ;
	auto &grid = this->_b.getGrid();
	const int xStart = (this->_width - grid[0].size() * bSize.second) / 2;
	const int yStart = (this->_height - grid.size() * bSize.first) / 2;
	auto putSnakeText = [&](size_t snakeIndex, const std::pair<int, int> &textCo)
							{
								this->_snakeText.applyBloc(img, textCo,
									(snake[snakeIndex].first) * bSize.second + xStart,
									yStart + (snake[snakeIndex].second) * bSize.first,
									zoom);
							};
	putSnakeText(0, std::make_pair(0 + appleDist, 3 + snakeOrientText[static_cast<int>(dir)] + 7 * this->_theme));
	for (size_t i = 1; i < snake.size() - 1; i++)
	{
		int xBdiff = snake[i].first - snake[i - 1].first;
		int yBdiff = snake[i].second - snake[i - 1].second;
		int xAdiff = snake[i + 1].first - snake[i].first;
		int yAdiff = snake[i + 1].second - snake[i].second;
		if ((xBdiff < 0 && yAdiff < 0)
			|| (yBdiff > 0 && xAdiff > 0))
			putSnakeText(i, std::make_pair(3, 2 + 7 * this->_theme));
		else if ((xBdiff < 0 && yAdiff > 0)
			|| (yBdiff < 0 && xAdiff > 0))
			putSnakeText(i, std::make_pair(5, 2 + 7 * this->_theme));
		else if ((xBdiff < 0 && !yAdiff)
			|| (xBdiff > 0 && !yAdiff))
			putSnakeText(i, std::make_pair(1, 2 + 7 * this->_theme));
		else if ((yBdiff < 0 && xAdiff < 0)
			|| (xBdiff > 0 && yAdiff > 0))
			putSnakeText(i, std::make_pair(4, 2 + 7 * this->_theme));
		else if ((yBdiff < 0 && !xAdiff)
			|| (yBdiff > 0 && !xAdiff))
			putSnakeText(i, std::make_pair(0, 2 + 7 * this->_theme));
		else if ((xBdiff > 0 && yAdiff < 0)
			|| (yBdiff > 0 && xAdiff < 0))
			putSnakeText(i, std::make_pair(2, 2 + 7 * this->_theme));
	}
	if (snake.size() > 1)
	{
		int xdiff = snake.back().first - snake[snake.size() - 2].first;
		int ydiff = snake.back().second - snake[snake.size() - 2].second;
		if (xdiff < 0)
			putSnakeText(snake.size() - 1, std::make_pair(9, 2 + 7 * this->_theme));
		else if (xdiff > 0)
			putSnakeText(snake.size() - 1, std::make_pair(7, 2 + 7 * this->_theme));
		else if (ydiff < 0)
			putSnakeText(snake.size() - 1, std::make_pair(8, 2 + 7 * this->_theme));
		else if (ydiff > 0)
			putSnakeText(snake.size() - 1, std::make_pair(6, 2 + 7 * this->_theme));
	}
}

void	TitleScreen::renderBoard(Image &img) const
{
	auto &grid = this->_b.getGrid();
	std::pair<int, int> bSize = this->_snakeText.getBlockSize();
	const float zoom = 6.f;
	bSize.first *= zoom;
	bSize.second *= zoom;
	const int pxWidth = grid[0].size() * bSize.second;
	const int pxHeight = grid.size() * bSize.first;
	const int xStart = (this->_width - pxWidth) / 2;
	const int yStart = (this->_height - pxHeight) / 2;
	for (int y = yStart; y < yStart + pxHeight; y += bSize.first)
	{
		for (int x = xStart; x < xStart + pxWidth; x += bSize.second)
		{
			GridValues v = grid[(y - yStart) / bSize.first][(x - xStart) / bSize.second];
			auto val = this->_bTextures[(y - yStart) / bSize.first][(x - xStart) / bSize.second];
			val.second += 7 * this->_theme;
			this->_snakeText.applyBloc(img, val, x, y, zoom);
			if (v == GridValues::GREEN_APPLE)
				this->_snakeText.applyBloc(img, std::make_pair(1, 21), x, y, zoom);
			else if (v == GridValues::RED_APPLE)
				this->_snakeText.applyBloc(img, std::make_pair(0, 21), x, y, zoom);
		}
	}
}

void	TitleScreen::render(Image &img)
{
	const Theme &t = THEMES[this->_theme % 3];
	img.colorImage(t.windowBg);
	renderBoard(img);
	renderSnake(img);
	for (Button &but : this->_buttons)
		but.render(img);
	switch (this->_theme % 3)
	{
		case 0:
			this->_desertTitleText.applyAll(img,
				(this->_width - this->_desertTitleText.width() * 3) / 2,
				(this->_height - this->_desertTitleText.height() * 3) / 2,
				3.f);
			break;
		
		case 1:
			this->_plainTitleText.applyAll(img,
				(this->_width - this->_plainTitleText.width() * 3) / 2,
				(this->_height - this->_plainTitleText.height() * 3) / 2,
				3.f);
			break;
		
		case 2:
			this->_waterTitleText.applyAll(img,
				(this->_width - this->_waterTitleText.width() * 3) / 2,
				(this->_height - this->_waterTitleText.height() * 3) / 2,
				3.f);
			break;
	}
}