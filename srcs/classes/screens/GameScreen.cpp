#include "learn2Slither.hpp"

#define MAX_PIXEL_WIDTH 891
#define MAX_PIXEL_HEIGHT 777
#define PIXEL_PAD_BOARD 8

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

static void	fillBoardWallText(Board const &b, std::vector<std::vector<std::pair<int, int>>> &bWT)
{
	bWT.reserve(4);
	size_t width = b.getWidth();
	size_t height = b.getHeight();
	const int tab[3] = {13, 14, 15};
	bWT.emplace_back(height, std::pair<int, int>(0, 0));
	bWT.emplace_back(height, std::pair<int, int>(0, 0));
	for (size_t i = 0; i < height; i++)
	{
		std::pair<int, int> &val = bWT[0][i];
		std::pair<int, int> &val2 = bWT[1][i];
		val.first = tab[std::rand() % 3];
		val.second = 1;
		val2.first = tab[std::rand() % 3];
		val2.second = 1;
	}
	bWT.emplace_back(width - 2, std::pair<int, int>(0, 0));
	bWT.emplace_back(width - 2, std::pair<int, int>(0, 0));
	for (size_t i = 0; i < width - 2; i++)
	{
		std::pair<int, int> &val = bWT[2][i];
		std::pair<int, int> &val2 = bWT[3][i];
		val.first = tab[std::rand() % 3];
		val.second = 1;
		val2.first = tab[std::rand() % 3];
		val2.second = 1;
	}
}

GameScreen::GameScreen(size_t width, size_t height, Engine &engine,
	Board board, Agent agent, unsigned int nbGames, std::string exportName):
	IScreen(width, height), _board(board), _agent(agent), _displayAgent(agent), _quitThread(false),
	_threadDone(false), _nbGames(nbGames), _gameCount(0), _boardZoom(0.f), _exportName(exportName),
	_bTextures(), _bWallTextures(),
	_snakeText(engine.getTextures().at("./assets/Snake.xpm")), _theme(engine.getTheme()),
	_stepTime(1.0), _step(), _boardRect(), _stats(), _options(), _logs(), _saveQuit()
{
	int cellSize = std::min(MAX_PIXEL_WIDTH / this->_board.getWidth(), MAX_PIXEL_HEIGHT / this->_board.getHeight());
	this->_boardZoom = static_cast<float>(cellSize) / this->_snakeText.getBlockSize().first;
	this->_step = std::chrono::steady_clock::now();
	const Theme &t = THEMES[this->_theme % 3];
	const std::vector<std::vector<GridValues>> &grid = this->_board.getGrid();
	const std::pair<int, int> &bs = this->_snakeText.getBlockSize();
	this->_boardRect = Rectangle((box){PIXEL_PAD_BOARD, PIXEL_PAD_BOARD,
				(int)((int)grid[0].size() * bs.second * this->_boardZoom) + 14, (int)this->_height - PIXEL_PAD_BOARD * 2},
				t.panel, 2, t.borderBox);

	initStats(t);
	initOptions(t);
	initLogs(t);

	std::string txt = (this->_exportName.size()) ? "Save and quit" : "Quit";
	box bRect = this->_boardRect.getDimentions();
	int padX = bRect.x + bRect.w + (((int)this->_width - (bRect.x + bRect.w)) / 2) - 150;
	this->_saveQuit = Button((box){padX, (int)this->_height - 55, 300, 40},
		t.accent, t.accentHover, t.accent, t.accent, t.accent, t.accent,
		Text(txt, 1.f, t.windowBg, t.windowBg), true,
		[this, &engine]()
		{
			this->_quitThread.store(true);
			while (!this->_threadDone.load())
				;
			
			if (this->_exportName.size())
				this->_agent.exportModel("./models/" + this->_exportName);
			engine.prepareNextScreen(std::make_unique<SelectScreen>(this->_width, this->_height, engine));
		}
		);
	
	fillBoardText(this->_board, this->_bTextures);
	fillBoardWallText(this->_board, this->_bWallTextures);

	std::thread thread(&GameScreen::trainingThread, this, this->_board);
	if (thread.joinable())
		thread.detach();
}

void	GameScreen::trainingThread(Board b)
{
	this->_mtx.lock();
	bool training = this->_agent.isTraining();
	this->_mtx.unlock();
	size_t maxMove = b.getWidth() * b.getHeight() * 20;
	while (this->_gameCount < this->_nbGames)
	{
		size_t nbTicks = 0;
		if (training)
		{
			while (1)
			{
				nbTicks++;
				this->_mtx.lock();
				Actions act = this->_agent.chooseAction();
				this->_mtx.unlock();
				double reward = b.snakeMove(act);
				Interpreter t(b.getSnakeViews(), reward, act,
										b.hasWon(), b.hasLost());
				this->_mtx.lock();
				this->_agent.updateQTable(t);
				this->_mtx.unlock();
				if (b.hasLost())
					break ;

				this->_mtx.lock();
				if (this->_quitThread)
				{
					this->_mtx.unlock();
					this->_threadDone.store(true);
					return ;
				}
				this->_mtx.unlock();
			}
		}
		else
		{
			while (nbTicks < maxMove)
			{
				nbTicks++;
				this->_mtx.lock();
				Actions act = this->_agent.chooseAction();
				this->_mtx.unlock();
				double reward = b.snakeMove(act);
				Interpreter t(b.getSnakeViews(), reward, act,
										b.hasWon(), b.hasLost());
				this->_mtx.lock();
				this->_agent.updateQTable(t);
				this->_mtx.unlock();
				if (b.hasLost())
					break ;

				this->_mtx.lock();
				if (this->_quitThread)
				{
					this->_mtx.unlock();
					this->_threadDone.store(true);
					return ;
				}
				this->_mtx.unlock();
			}
		}
		this->_mtx.lock();
		this->_gameCount++;
		size_t sSize = b.getSnakeSize();
		if (sSize >= 10)
			this->_stats.nbReached10++;
		this->_stats.avgSnakeSize += sSize;
		this->_stats.snakeMaxSize = std::max(this->_stats.snakeMaxSize, sSize);
		this->_stats.avgTickDuration += nbTicks;
		if ((!training && nbTicks < maxMove) || training)
			this->_stats.maxTickDuration = std::max(this->_stats.maxTickDuration, nbTicks);

		this->_agent.decayExploration();
		this->_agent.incrementTotalGames();
		b.reset();
		this->_agent.setState(Interpreter(b.getSnakeViews(),
				0, Actions::FORWARD, 0, 0).getState());
		
		this->_stats.values[0].first.setText(std::to_string(this->_gameCount) + "/" + std::to_string(this->_nbGames));
		this->_stats.values[1].first.setText(std::to_string(this->_stats.nbReached10));
		this->_stats.values[2].first.setText(std::to_string(this->_stats.snakeMaxSize));
		this->_stats.values[3].first.setText(std::format("{:.2f}", this->_stats.avgSnakeSize / (float)this->_gameCount));
		this->_stats.values[4].first.setText(std::to_string(this->_stats.maxTickDuration));
		this->_stats.values[5].first.setText(std::format("{:.2f}", this->_stats.avgTickDuration / (float)this->_gameCount));
		this->_mtx.unlock();
		if (this->_quitThread.load())
			break ;
	}
	this->_threadDone.store(true);
}

void	GameScreen::initStats(const Theme &t)
{
	Stats &s = this->_stats;
	const box &bRect = this->_boardRect.getDimentions();
	int leftX = bRect.x + bRect.w + PIXEL_PAD_BOARD;
	int rightX = leftX + (int)this->_width - PIXEL_PAD_BOARD - leftX;
	s.statsRect = CornerLessRect((box){leftX, PIXEL_PAD_BOARD,
				(int)this->_width - PIXEL_PAD_BOARD - leftX, 200},
				t.panel, 2, t.borderBox, (uint8_t)CornerLessRect::Corners::TOP_RIGHT,
				(box){0, 0, 95, 35});
	
	s.title = std::make_pair(
		Text("Statistics", 1.2f, t.title, t.title),
		std::array<int, 2>({leftX + 5, PIXEL_PAD_BOARD + 10}));
	
	s.names.emplace_back(std::make_pair(
		Text("Game Count", 1.f, t.textMain, t.textMain),
		std::array<int, 2>({leftX + 5, s.title.second[1] + 45})
	));
	s.names.emplace_back(std::make_pair(
		Text("Nb reached 10", 1.f, t.textMain, t.textMain),
		std::array<int, 2>({leftX + 5, s.names.back().second[1] + 25})
	));
	s.names.emplace_back(std::make_pair(
		Text("Snake max size", 1.f, t.textMain, t.textMain),
		std::array<int, 2>({leftX + 5, s.names.back().second[1] + 25})
	));
	s.names.emplace_back(std::make_pair(
		Text("Snake average size", 1.f, t.textMain, t.textMain),
		std::array<int, 2>({leftX + 5, s.names.back().second[1] + 25})
	));
	s.names.emplace_back(std::make_pair(
		Text("Max tick duration", 1.f, t.textMain, t.textMain),
		std::array<int, 2>({leftX + 5, s.names.back().second[1] + 25})
	));
	s.names.emplace_back(std::make_pair(
		Text("Average tick duration", 1.f, t.textMain, t.textMain),
		std::array<int, 2>({leftX + 5, s.names.back().second[1] + 25})
	));

	s.values.emplace_back(std::make_pair(
		Text(std::to_string(this->_gameCount) + "/" + std::to_string(this->_nbGames), 1.f, t.textSecondary, t.textSecondary),
		std::array<int, 2>({rightX - 5, s.title.second[1] + 45})
	));
	s.values.emplace_back(std::make_pair(
		Text(std::to_string(s.nbReached10), 1.f, t.textSecondary, t.textSecondary),
		std::array<int, 2>({rightX - 5, s.values.back().second[1] + 25})
	));
	s.values.emplace_back(std::make_pair(
		Text(std::to_string(s.snakeMaxSize), 1.f, t.textSecondary, t.textSecondary),
		std::array<int, 2>({rightX - 5, s.values.back().second[1] + 25})
	));
	s.values.emplace_back(std::make_pair(
		Text(std::format("{:.2f}", s.avgSnakeSize), 1.f, t.textSecondary, t.textSecondary),
		std::array<int, 2>({rightX - 5, s.values.back().second[1] + 25})
	));
	s.values.emplace_back(std::make_pair(
		Text(std::to_string(s.maxTickDuration), 1.f, t.textSecondary, t.textSecondary),
		std::array<int, 2>({rightX - 5, s.values.back().second[1] + 25})
	));
	s.values.emplace_back(std::make_pair(
		Text(std::format("{:.2f}", s.avgTickDuration), 1.f, t.textSecondary, t.textSecondary),
		std::array<int, 2>({rightX - 5, s.values.back().second[1] + 25})
	));
}

void	GameScreen::initOptions(const Theme &t)
{
	Options &o = this->_options;
	const box &bRect = this->_boardRect.getDimentions();
	this->_options.tickSpeed = 1;
	int leftX = bRect.x + bRect.w + PIXEL_PAD_BOARD;
	int w = (int)this->_width - PIXEL_PAD_BOARD - leftX;
	o.optionsRect = Rectangle((box){leftX, 218, w, 150}, t.panel, 2, t.borderBox);
	o.title = std::make_pair(
		Text("Options", 1.2f, t.title, t.title),
		std::array<int, 2>({leftX + 5, 228}));
	
	o.names.emplace_back(std::make_pair(
		Text("Tick speed", 1.f, t.textMain, t.textMain),
		std::array<int, 2>({leftX + 5, o.title.second[1] + 45})
	));

	o.values.emplace_back(std::make_pair(
		Text(std::to_string(o.tickSpeed) + "/sec", 1.f, t.textSecondary, t.textSecondary),
		std::array<int, 2>({leftX + w - 10, o.names[0].second[1]})
	));

	o.tickSlider = Slider<int>((box){leftX + 10, o.names[0].second[1] + 25, w - 20, 3},
		t.borderBox, t.disabled, t.accent, t.textBright, t.borderBtn, t.borderHover, t.muted, t.muted, 1, 100);
	
	o.pauseBtn = Button((box){leftX + w / 5 - 50, o.names[0].second[1] + 45, 100, 40},
		t.inner, t.hover, t.borderBtn, t.borderHover, t.hover, t.borderHover,
		Text("Pause", 1.f, t.textMain, t.textMain), true,
		[this]()
		{
			if (!this->_options.pause)
			{
				this->_logs.logs.addLog("Game paused", Logs::Colors::SUCCESS);
				this->_options.pauseBtn.setText("Unpause");
				this->_options.stepBtn.activate();
			}
			else
			{
				this->_logs.logs.addLog("Game unpaused", Logs::Colors::SUCCESS);
				this->_options.pauseBtn.setText("Pause");
				this->_options.stepBtn.desactivate();
			}
			this->_options.pause = !this->_options.pause;
		}
		);
	
	o.stepBtn = Button((box){leftX + w * 2 / 5 - 50, o.names[0].second[1] + 45, 100, 40},
		t.inner, t.hover, t.borderBtn, t.borderHover, t.hover, t.borderHover,
		Text("Step", 1.f, t.textMain, t.textMain), false,
		[this]()
		{
			if (!this->_options.step)
				this->_options.step = true;
		}
		);

	o.boardSnakeViewBtn = Button((box){leftX + w * 3 / 5 - 50, o.names[0].second[1] + 45, 100, 40},
		t.inner, t.hover, t.borderBtn, t.borderHover, t.hover, t.borderHover,
		Text("Snake view", 1.f, t.textMain, t.textMain), true,
		[this]()
		{
			if (!this->_options.boardSnakeView)
			{
				this->_logs.logs.addLog("Display set to Snake view", Logs::Colors::SUCCESS);
				this->_options.boardSnakeViewBtn.setText("Board view");
			}
			else
			{
				this->_logs.logs.addLog("Display set to Board view", Logs::Colors::SUCCESS);
				this->_options.boardSnakeViewBtn.setText("Snake view");
			}
			this->_options.boardSnakeView = !this->_options.boardSnakeView;
		}
		);

	o.killSnake = Button((box){leftX + w * 4 / 5 - 50, o.names[0].second[1] + 45, 100, 40},
		t.inner, t.logError, t.borderBtn, t.borderHover, t.hover, t.borderHover,
		Text("Kill snake", 1.f, t.textMain, t.textBright), true,
		[this]()
		{
			this->_logs.logs.addLog("Snake has been killed manually with a size of "
				+ std::to_string(this->_board.getSnakeSize()), Logs::Colors::ERROR);

			this->_board.reset();
			if (!this->_threadDone.load())
			{
				this->_mtx.lock();
				this->_displayAgent = this->_agent;
				this->_mtx.unlock();
			}
			this->_displayAgent.setState(Interpreter(this->_board.getSnakeViews(),
					0, Actions::FORWARD, 0, 0).getState());
		}
	);
}

void	GameScreen::initLogs(const Theme &t)
{
	Logsbox &l = this->_logs;
	const box &bRect = this->_boardRect.getDimentions();
	int leftX = bRect.x + bRect.w + PIXEL_PAD_BOARD;
	box lRect = {leftX, 378, (int)this->_width - PIXEL_PAD_BOARD - leftX, 352};
	l.logsRect = Rectangle(lRect, t.panel, 2, t.borderBox);
	l.title = std::make_pair(
		Text("Logs", 1.2f, t.title, t.title),
		std::array<int, 2>({leftX + 5, lRect.y + 10}));
	
	l.logs = Logs((box){leftX + 5, lRect.y + 35, lRect.w - 10, lRect.h - 40}, t.terminalBg, t.borderBox,
		t.logInfo, t.logSuccess, t.logWarn, t.logError);
}

void	GameScreen::updateTheme(void)
{
	const Theme &t = THEMES[this->_theme % 3];
	this->_boardRect.setColors(t.panel, t.borderBox);

	this->_stats.statsRect.setColors(t.panel, t.borderBox);
	this->_stats.title.first.setColors(t.title, t.title);
	for (auto &txt : this->_stats.names)
		txt.first.setColors(t.textMain, t.textMain);
	this->_mtx.lock();
	for (auto &txt : this->_stats.values)
		txt.first.setColors(t.textSecondary, t.textSecondary);
	this->_mtx.unlock();

	this->_options.optionsRect.setColors(t.panel, t.borderBox);
	this->_options.title.first.setColors(t.title, t.title);
	for (auto &txt : this->_options.names)
		txt.first.setColors(t.textMain, t.textMain);
	for (auto &txt : this->_options.values)
		txt.first.setColors(t.textSecondary, t.textSecondary);
	this->_options.tickSlider.setColors(t.borderBox, t.disabled, t.accent, t.textBright, t.borderBtn, t.borderHover, t.muted, t.muted);
	this->_options.pauseBtn.setColors(t.inner, t.hover, t.borderBtn, t.borderHover, t.hover, t.borderHover, t.textMain, t.textBright);
	this->_options.stepBtn.setColors(t.inner, t.hover, t.borderBtn, t.borderHover, t.hover, t.borderHover, t.textMain, t.textBright);
	this->_options.boardSnakeViewBtn.setColors(t.inner, t.hover, t.borderBtn, t.borderHover, t.hover, t.borderHover, t.textMain, t.textBright);
	this->_options.killSnake.setColors(t.inner, t.logError, t.borderBtn, t.borderHover, t.hover, t.borderHover, t.textMain, t.textBright);

	this->_logs.logsRect.setColors(t.panel, t.borderBox);
	this->_logs.title.first.setColors(t.title, t.title);
	this->_logs.logs.setColors(t.terminalBg, t.borderBox, t.logInfo, t.logSuccess, t.logWarn, t.logError);

	this->_saveQuit.setColors(t.accent, t.accentHover, t.accent, t.accent, t.accent, t.accent, t.windowBg, t.windowBg);
}

void	GameScreen::update(void)
{
	if (this->_options.pause)
	{
		if (!this->_options.step)
			return ;
		this->_options.step = false;
	}
	else
	{
		if (std::chrono::duration<double>(std::chrono::steady_clock::now() - this->_step).count() < this->_stepTime)
			return ;
		this->_step = std::chrono::steady_clock::now();
	}

	Actions act = this->_displayAgent.chooseAction();
	const Directions dir = this->_board.getSnakeOrientation();
	if ((act == Actions::FORWARD && dir == Directions::NORTH)
		|| (act == Actions::LEFT && dir == Directions::EAST)
		|| (act == Actions::RIGHT && dir == Directions::WEST))
		this->_logs.logs.addLog("Snake move UP", Logs::Colors::INFO);
	else if ((act == Actions::FORWARD && dir == Directions::EAST)
		|| (act == Actions::LEFT && dir == Directions::SOUTH)
		|| (act == Actions::RIGHT && dir == Directions::NORTH))
		this->_logs.logs.addLog("Snake move RIGHT", Logs::Colors::INFO);
	else if ((act == Actions::FORWARD && dir == Directions::SOUTH)
		|| (act == Actions::LEFT && dir == Directions::WEST)
		|| (act == Actions::RIGHT && dir == Directions::EAST))
		this->_logs.logs.addLog("Snake move DOWN", Logs::Colors::INFO);
	else
		this->_logs.logs.addLog("Snake move LEFT", Logs::Colors::INFO);
	double reward = this->_board.snakeMove(act);
	if (reward > 0)
		this->_logs.logs.addLog("Snake has eaten a green apple", Logs::Colors::SUCCESS);
	else if (reward == -10)
		this->_logs.logs.addLog("Snake has eaten a red apple", Logs::Colors::WARN);
	Interpreter t(this->_board.getSnakeViews(), reward, act,
							this->_board.hasWon(), this->_board.hasLost());
	this->_displayAgent.updateQTable(t);
	if (this->_board.hasLost())
	{
		this->_logs.logs.addLog("Snake has lost with a size of "
			+ std::to_string(this->_board.getSnakeSize()), Logs::Colors::ERROR);

		this->_board.reset();
		if (!this->_threadDone.load())
		{
			this->_mtx.lock();
			this->_displayAgent = this->_agent;
			this->_mtx.unlock();
		}
		this->_displayAgent.setState(Interpreter(this->_board.getSnakeViews(),
				0, Actions::FORWARD, 0, 0).getState());
	}
}

void	GameScreen::onKeyDown(int keycode)
{
	updateKeyHooks(static_cast<keycodes>(keycode), HOOK_DOWN);
}

void	GameScreen::onKeyUp(int keycode)
{
	updateKeyHooks(static_cast<keycodes>(keycode), HOOK_UP);
}

void	GameScreen::updateHover(int x, int y)
{
	this->_options.tickSlider.clearHover();
	this->_options.tickSlider.hoverIfOnSlider(x, y);

	this->_options.pauseBtn.clearHover();
	this->_options.pauseBtn.hoverIfOnButton(x, y);

	this->_options.stepBtn.clearHover();
	this->_options.stepBtn.hoverIfOnButton(x, y);

	this->_options.boardSnakeViewBtn.clearHover();
	this->_options.boardSnakeViewBtn.hoverIfOnButton(x, y);

	this->_options.killSnake.clearHover();
	this->_options.killSnake.hoverIfOnButton(x, y);

	this->_saveQuit.clearHover();
	this->_saveQuit.hoverIfOnButton(x, y);
}

void	GameScreen::onMouseDown(int button, int x, int y)
{
	updateHover(x, y);
	if (this->_options.tickSlider.isMouseOn())
	{
		this->_options.tickSlider.click(x, this->_options.tickSpeed);
		this->_stepTime = 1.0 / this->_options.tickSpeed;
		this->_options.values[0].first.setText(std::to_string(this->_options.tickSpeed) + "/sec");
	}
	if (this->_options.pauseBtn.isMouseOn())
	{
		this->_options.pauseBtn.click();
		this->_options.pauseBtn.setPressed(false);
	}
	if (this->_options.stepBtn.isMouseOn())
	{
		this->_options.stepBtn.click();
		this->_options.stepBtn.setPressed(false);
	}
	if (this->_options.boardSnakeViewBtn.isMouseOn())
	{
		this->_options.boardSnakeViewBtn.click();
		this->_options.boardSnakeViewBtn.setPressed(false);
	}
	if (this->_options.killSnake.isMouseOn())
	{
		this->_options.killSnake.click();
		this->_options.killSnake.setPressed(false);
	}
	if (this->_saveQuit.isMouseOn())
		this->_saveQuit.click();
	updateMouseHooks(button, HOOK_DOWN);
}

void	GameScreen::onMouseUp(int button, int x, int y)
{
	updateHover(x, y);
	updateMouseHooks(button, HOOK_UP);
}

void	GameScreen::onMouseMove(int x, int y)
{
	if (!this->_hooks.mouseLeft)
		updateHover(x, y);
	if (this->_hooks.mouseLeft)
	{
		if (this->_options.tickSlider.isMouseOn())
		{
			this->_options.tickSlider.click(x, this->_options.tickSpeed);
			this->_stepTime = 1.0 / this->_options.tickSpeed;
			this->_options.values[0].first.setText(std::to_string(this->_options.tickSpeed) + "/sec");
		}
	}
}

void	GameScreen::renderSnake(Image &img) const
{
	Directions dir = this->_board.getSnakeOrientation();
	std::pair<int, int> bSize = this->_snakeText.getBlockSize();
	std::array<int, 4>	snakeOrientText({0, 3, 2, 1});
	const auto &views = this->_board.getSnakeViews();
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
	float zoom = this->_boardZoom;
	bSize.first *= zoom;
	bSize.second *= zoom;
	const std::pair<int, int> headPos = this->_board.getSnakeHeadPos();
	auto &snake = this->_board.getSnakePos();
	if (!snake.size())
		return ;
	auto &grid = this->_board.getGrid();
	const int yStart = (this->_height - grid.size() * bSize.first) / 2;
	auto putSnakeText = [&](size_t snakeIndex, const std::pair<int, int> &textCo)
							{
								this->_snakeText.applyBloc(img, textCo,
									(snake[snakeIndex].first) * bSize.second + PIXEL_PAD_BOARD + 7,
									yStart + (snake[snakeIndex].second) * bSize.first,
									zoom);
							};
	putSnakeText(0, std::make_pair(0 + appleDist, 3 + snakeOrientText[static_cast<int>(dir)] + 7 * this->_theme));
	for (size_t i = 1; i < snake.size() - 1; i++)
	{
		if (this->_options.boardSnakeView
			&& snake[i].first != headPos.first && snake[i].second != headPos.second)
			continue ;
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
		if (this->_options.boardSnakeView
			&& snake.back().first != headPos.first && snake.back().second != headPos.second)
			;
		else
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
}

void	GameScreen::renderBoard(Image &img) const
{
	auto &grid = this->_board.getGrid();
	std::pair<int, int> bSize = this->_snakeText.getBlockSize();
	const float zoom = this->_boardZoom;
	bSize.first *= zoom;
	bSize.second *= zoom;
	const int pxWidth = grid[0].size() * bSize.second;
	const int pxHeight = grid.size() * bSize.first;
	const int xStart = PIXEL_PAD_BOARD + 7;
	const int yStart = (this->_height - pxHeight) / 2;
	const std::pair<int, int> headPos = this->_board.getSnakeHeadPos();

	this->_boardRect.render(img);

	for (int y = yStart; y < yStart + pxHeight; y += bSize.first)
	{
		int yGrid = (y - yStart) / bSize.first;
		for (int x = xStart; x < xStart + pxWidth; x += bSize.second)
		{
			int xGrid = (x - xStart) / bSize.second;
			if (this->_options.boardSnakeView
				&& xGrid != headPos.first && yGrid != headPos.second)
				continue ;
			GridValues v = grid[yGrid][xGrid];
			auto val = this->_bTextures[yGrid][xGrid];
			val.second += 7 * this->_theme;
			this->_snakeText.applyBloc(img, val, x, y, zoom);
			if (v == GridValues::GREEN_APPLE)
				this->_snakeText.applyBloc(img, std::make_pair(1, 21), x, y, zoom);
			else if (v == GridValues::RED_APPLE)
				this->_snakeText.applyBloc(img, std::make_pair(0, 21), x, y, zoom);
		}
	}
	renderSnake(img);
	for (int y = yStart; y < yStart + pxHeight; y += bSize.first)
	{
		int yGrid = (y - yStart) / bSize.first;
		if (this->_options.boardSnakeView && yGrid != headPos.second)
			continue ;
		auto val = this->_bWallTextures[0][yGrid];
		auto val2 = this->_bWallTextures[1][yGrid];
		val.second += 7 * this->_theme;
		val2.second += 7 * this->_theme;
		this->_snakeText.applyBloc(img, val, xStart, y, zoom);
		this->_snakeText.applyBloc(img, val2, xStart + pxWidth - bSize.second, y, zoom);
	}
	for (int x = xStart + bSize.second; x < xStart + pxWidth - bSize.second; x += bSize.second)
	{
		int xGrid = (x - xStart) / bSize.second;
		if (this->_options.boardSnakeView && xGrid != headPos.first)
			continue ;
		auto val = this->_bWallTextures[2][xGrid - 1];
		auto val2 = this->_bWallTextures[3][xGrid - 1];
		val.second += 7 * this->_theme;
		val2.second += 7 * this->_theme;
		this->_snakeText.applyBloc(img, val, x, yStart + pxHeight - bSize.first, zoom);
		this->_snakeText.applyBloc(img, val2, x, yStart, zoom);
	}
}

void	GameScreen::renderStats(Image &img)
{
	const Stats &s = this->_stats;
	s.statsRect.render(img);
	s.title.first.render(s.title.second[0], s.title.second[1], img, Text::HAlign::Left, Text::VAlign::Top);
	for (auto &txt : s.names)
		txt.first.render(txt.second[0], txt.second[1], img, Text::HAlign::Left, Text::VAlign::Center);
	this->_mtx.lock();
	for (auto &txt : s.values)
		txt.first.render(txt.second[0], txt.second[1], img, Text::HAlign::Right, Text::VAlign::Center);
	this->_mtx.unlock();
}

void	GameScreen::renderOptions(Image &img)
{
	Options &o = this->_options;
	o.optionsRect.render(img);
	o.title.first.render(o.title.second[0], o.title.second[1], img, Text::HAlign::Left, Text::VAlign::Top);
	for (auto &txt : o.names)
		txt.first.render(txt.second[0], txt.second[1], img, Text::HAlign::Left, Text::VAlign::Center);
	for (auto &txt : o.values)
		txt.first.render(txt.second[0], txt.second[1], img, Text::HAlign::Right, Text::VAlign::Center);
	o.tickSlider.render(img);
	o.pauseBtn.render(img);
	o.stepBtn.render(img);
	o.boardSnakeViewBtn.render(img);
	o.killSnake.render(img);
}

void	GameScreen::renderLogs(Image &img) const
{
	const Logsbox &l = this->_logs;
	l.logsRect.render(img);
	l.title.first.render(l.title.second[0], l.title.second[1], img, Text::HAlign::Left, Text::VAlign::Top);
	l.logs.render(img);
}

void	GameScreen::render(Image &img)
{
	const Theme &t = THEMES[this->_theme % 3];
	img.colorImage(t.windowBg);
	renderStats(img);
	renderOptions(img);
	renderLogs(img);
	renderBoard(img);
	this->_saveQuit.render(img);
}